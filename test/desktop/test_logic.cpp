// Desktop unit tests for the pure logic layer (no Arduino, no hardware).
//
// Build & run:  bash test/desktop/run_tests.sh
//
// The logic layer takes timestamps and thresholds from the caller, so these
// tests drive it with a simulated clock and assert the exact behaviour that
// the firmware relies on.

#include <cstdio>
#include <cstdint>

#include "../../src/config.h"
#include "../../src/logic/access_control.h"
#include "../../src/logic/button_press_logic.h"
#include "../../src/logic/door_lock_state.h"
#include "../../src/logic/nfc_poll_logic.h"

namespace {

int g_checks = 0;
int g_failures = 0;
const char* g_case = "";

void beginCase(const char* name) {
    g_case = name;
    std::printf("[CASE] %s\n", name);
}

void check(bool condition, const char* what) {
    ++g_checks;
    if (!condition) {
        ++g_failures;
        std::printf("  FAIL: %s (%s)\n", what, g_case);
    }
}

const DoorLockState::Timings kTimings{2000, 10000, 60000};

// ---- State machine ---------------------------------------------------------

void test_initial_state() {
    beginCase("initial state is Idle and locked");
    DoorLockState m;
    m.begin(kTimings);
    check(m.state() == DoorLockState::State::Idle, "state == Idle");
    check(!m.isUnlocked(), "relay must not be energized");
    check(!m.lockRequested(), "no lock request yet");
}

void test_unlock_then_open_then_close() {
    beginCase("unlock -> door opens -> door closes -> auto lock");
    DoorLockState m;
    m.begin(kTimings);

    m.triggerUnlock(1000);
    check(m.state() == DoorLockState::State::Unlocked, "armed");
    check(m.isUnlocked(), "relay energized");

    // Regression: the original firmware froze here and never locked again.
    m.update(false, 1100);  // door opened
    check(m.state() == DoorLockState::State::DoorOpened, "door opened");
    check(m.isUnlocked(), "still energized while door is open");

    m.update(true, 5000);  // door closed
    check(m.state() == DoorLockState::State::DoorClosedConfirm, "confirming close");
    check(m.isUnlocked(), "still energized during confirmation");

    m.update(true, 6999);  // 1999ms closed: not yet
    check(m.state() == DoorLockState::State::DoorClosedConfirm, "confirmation not elapsed");

    m.update(true, 7000);  // exactly 2000ms closed
    check(m.lockRequested(), "lock requested at confirmation boundary");
    check(!m.isUnlocked(), "relay must drop");

    m.reset();
    check(m.state() == DoorLockState::State::Idle, "back to Idle after reset");
    check(!m.isUnlocked(), "locked after reset");
}

void test_door_reopens_during_confirmation() {
    beginCase("door bouncing open restarts the close confirmation");
    DoorLockState m;
    m.begin(kTimings);
    m.triggerUnlock(0);
    m.update(false, 100);   // opened
    m.update(true, 1000);   // closed -> confirming
    m.update(false, 2500);  // bounced open again
    check(m.state() == DoorLockState::State::DoorOpened, "back to DoorOpened");
    check(m.isUnlocked(), "still energized");

    m.update(true, 3000);   // closed again -> timer must restart here
    m.update(true, 4500);   // only 1500ms since the new close
    check(!m.lockRequested(), "must not lock using the stale timer");
    m.update(true, 5000);   // 2000ms since the new close
    check(m.lockRequested(), "locks after the fresh confirmation window");
}

void test_safety_timeout_when_door_never_opens() {
    beginCase("safety timeout locks when the door is never opened");
    DoorLockState m;
    m.begin(kTimings);
    m.triggerUnlock(500);
    m.update(true, 10499);
    check(!m.lockRequested(), "not yet at 9999ms");
    m.update(true, 10500);  // exactly 10000ms
    check(m.lockRequested(), "locks at the safety timeout boundary");
}

void test_open_door_is_not_subject_to_safety_timeout() {
    beginCase("an opened door waits for a real close, not the safety timeout");
    DoorLockState m;
    m.begin(kTimings);
    m.triggerUnlock(0);
    m.update(false, 100);       // door opened early
    m.update(false, 59999);     // far past the 10s safety timeout, under the 60s cap
    check(m.state() == DoorLockState::State::DoorOpened, "stays DoorOpened");
    check(m.isUnlocked(), "must not lock while someone is in the doorway");
    check(!m.openTimedOut(), "no forced-lock flag before the cap");
}

void test_open_door_hard_cap() {
    beginCase("a door held open is force-locked at the 60s cap");
    DoorLockState m;
    m.begin(kTimings);
    m.triggerUnlock(0);
    m.update(false, 100);       // opened
    m.update(false, 59999);     // 59999ms energized: not yet
    check(!m.lockRequested(), "cap not reached at 59999ms");
    m.update(false, 60000);     // exactly 60000ms
    check(m.lockRequested(), "forced lock at the cap boundary");
    check(m.openTimedOut(), "forced-lock flag is set");
    check(!m.isUnlocked(), "relay must drop");

    // After the caller resets, the machine is Idle: a later close does not
    // re-arm anything; a new swipe/button press is required.
    m.reset();
    check(!m.openTimedOut(), "reset clears the flag");
    m.update(true, 61000);
    check(m.state() == DoorLockState::State::Idle, "stays Idle after forced lock");
}

void test_rearm_clears_open_timeout_flag() {
    beginCase("re-arming after a forced lock starts a fresh cycle");
    DoorLockState m;
    m.begin(kTimings);
    m.triggerUnlock(0);
    m.update(false, 100);
    m.update(false, 60000);     // forced lock
    check(m.openTimedOut(), "flag set by the cap");
    m.reset();

    m.triggerUnlock(70000);     // new swipe
    check(!m.openTimedOut(), "re-arm clears the stale flag");
    m.update(false, 70100);     // opened again
    m.update(false, 129999);    // 59999ms since the new arm
    check(!m.lockRequested(), "fresh cycle uses the new start time");
    m.update(false, 130000);    // 60000ms since the new arm
    check(m.lockRequested() && m.openTimedOut(), "cap applies to the new cycle");
}

void test_open_cap_across_millis_wraparound() {
    beginCase("the open-door cap survives the millis() wraparound");
    DoorLockState m;
    m.begin(kTimings);
    const uint32_t nearMax = 0xFFFFFFFFu - 5000u;
    m.triggerUnlock(nearMax);
    m.update(false, nearMax + 10u);      // opened
    m.update(false, nearMax + 59999u);   // wraps past zero, under the cap
    check(!m.lockRequested(), "cap not reached across the wrap");
    m.update(false, nearMax + 60000u);
    check(m.lockRequested() && m.openTimedOut(), "cap works across the wrap");
}

void test_rearm_restarts_safety_timeout() {
    beginCase("re-arming while unlocked restarts the safety timeout");
    DoorLockState m;
    m.begin(kTimings);
    m.triggerUnlock(0);
    m.triggerUnlock(9000);      // second swipe / button press
    m.update(true, 15000);      // 6000ms since re-arm
    check(!m.lockRequested(), "old start time must not be used");
    m.update(true, 19000);      // 10000ms since re-arm
    check(m.lockRequested(), "locks 10s after the re-arm");
}

void test_idle_and_locking_are_inert() {
    beginCase("Idle ignores updates; Locking waits for reset()");
    DoorLockState m;
    m.begin(kTimings);
    m.update(false, 100);
    m.update(true, 999999);
    check(m.state() == DoorLockState::State::Idle, "Idle is inert");

    m.triggerUnlock(0);
    m.update(true, 10000);
    check(m.lockRequested(), "reached Locking");
    m.update(false, 20000);
    m.update(true, 30000);
    check(m.lockRequested(), "Locking is terminal until reset()");
}

void test_millis_wraparound() {
    beginCase("timing survives the 32-bit millis() wraparound");
    DoorLockState m;
    m.begin(kTimings);

    const uint32_t nearMax = 0xFFFFFFFFu - 5000u;
    m.triggerUnlock(nearMax);
    m.update(true, nearMax + 9999u);   // wraps past zero
    check(!m.lockRequested(), "not yet across the wrap");
    m.update(true, nearMax + 10000u);
    check(m.lockRequested(), "safety timeout works across the wrap");

    m.reset();
    m.triggerUnlock(nearMax);
    m.update(false, nearMax + 10u);
    m.update(true, nearMax + 1000u);
    m.update(true, nearMax + 2999u);
    check(!m.lockRequested(), "confirmation not yet across the wrap");
    m.update(true, nearMax + 3000u);
    check(m.lockRequested(), "close confirmation works across the wrap");
}

// ---- NFC poll phase machine ------------------------------------------------

const NfcPollLogic::Timings kPollTimings{200, 120, 2000, 5};

void test_poll_waits_for_retry_interval() {
    beginCase("a poll starts only after the retry interval");
    NfcPollLogic p;
    p.begin(kPollTimings, 0);
    check(p.phase() == NfcPollLogic::Phase::Idle, "starts Idle");
    check(!p.tick(199), "no poll before 200ms");
    check(p.tick(200), "poll due at exactly 200ms");
    check(!p.tick(201), "only one poll per interval");
}

void test_poll_success_enters_cooldown() {
    beginCase("a successful read pauses polling for the cooldown");
    NfcPollLogic p;
    p.begin(kPollTimings, 0);
    check(p.tick(200), "poll starts");
    p.started(200);
    check(p.phase() == NfcPollLogic::Phase::WaitResponse, "waiting for response");

    p.pollResult(0, 250);
    check(p.phase() == NfcPollLogic::Phase::WaitResponse, "still waiting while 0");

    p.pollResult(1, 300);
    check(p.phase() == NfcPollLogic::Phase::Cooldown, "cooldown after a UID");

    check(!p.tick(2299), "no poll during cooldown");
    check(p.phase() == NfcPollLogic::Phase::Cooldown, "still cooling down");
    check(p.tick(2300), "poll resumes at the cooldown boundary");
    check(p.phase() == NfcPollLogic::Phase::Idle, "back to Idle after cooldown");
}

void test_poll_no_card_retries_after_interval() {
    beginCase("no card returns to Idle and retries after the interval");
    NfcPollLogic p;
    p.begin(kPollTimings, 0);
    check(p.tick(200), "poll starts");
    p.started(200);

    p.pollResult(-1, 260);
    check(p.phase() == NfcPollLogic::Phase::Idle, "Idle after no card");
    check(!p.tick(459), "no retry before the interval");
    check(p.tick(460), "retry after 200ms");
}

void test_poll_response_budget() {
    beginCase("the response budget bounds one transaction");
    NfcPollLogic p;
    p.begin(kPollTimings, 0);
    check(p.tick(200), "poll starts");
    p.started(200);
    check(!p.tick(250), "tick is inert while waiting for the response");

    check(!p.responseExpired(319), "not expired at 119ms");
    check(p.responseExpired(320), "expired at exactly 120ms");

    // Aborting drains and returns to Idle with a fresh interval.
    p.aborted(320);
    check(p.phase() == NfcPollLogic::Phase::Idle, "Idle after abort");
    check(!p.tick(519), "interval restarts from the abort time");
    check(p.tick(520), "next poll after the interval");
}

void test_poll_send_failure_retries_later() {
    beginCase("a poll whose command was not acknowledged retries later");
    NfcPollLogic p;
    p.begin(kPollTimings, 0);
    check(p.tick(200), "poll due");
    check(!p.sendFailed(200), "a single failure is not a lost link");
    check(p.phase() == NfcPollLogic::Phase::Idle, "stays Idle");
    check(!p.tick(399), "no immediate retry");
    check(p.tick(400), "retries after the interval");
}

void test_poll_consecutive_failures_mark_link_lost() {
    beginCase("consecutive un-ACKed polls are reported as a lost link");
    NfcPollLogic p;
    p.begin(kPollTimings, 0);
    uint32_t t = 200;
    bool lost = false;
    for (uint16_t i = 1; i <= kPollTimings.sendFailureLimit; ++i) {
        check(p.tick(t), "poll due on every retry");
        lost = p.sendFailed(t);
        check(p.consecutiveSendFailures() == i, "failure streak counts up");
        if (i < kPollTimings.sendFailureLimit) {
            check(!lost, "still below the limit: link not lost yet");
        }
        t += 200;
    }
    check(lost, "link reported lost at the threshold");
    // Further failures keep reporting lost (caller already demoted it).
    check(p.tick(t), "still polling");
    check(p.sendFailed(t), "stays lost past the threshold");
}

void test_poll_started_clears_failure_streak() {
    beginCase("one acknowledged poll clears the failure streak");
    NfcPollLogic p;
    p.begin(kPollTimings, 0);
    uint32_t t = 200;
    for (int i = 0; i < 4; ++i) {
        p.tick(t);
        check(!p.sendFailed(t), "under the limit");
        t += 200;
    }
    check(p.consecutiveSendFailures() == 4, "four failures recorded");

    check(p.tick(t), "poll due");
    p.started(t);
    check(p.consecutiveSendFailures() == 0, "streak reset by a success");
    p.pollResult(-1, t + 50);  // no card: back to Idle, not a send failure
    t += 250;                  // retry interval restarts at the no-card result
    check(p.consecutiveSendFailures() == 0, "a no-card result keeps the streak at 0");

    // A fresh streak starts from zero: the next 4 failures are not enough.
    for (int i = 0; i < 4; ++i) {
        check(p.tick(t), "poll due in the fresh streak");
        check(!p.sendFailed(t), "fresh streak stays under the limit");
        t += 200;
    }
    check(p.tick(t), "poll due for the fifth failure");
    check(p.sendFailed(t), "fifth failure in the fresh streak is lost");
}

void test_poll_begin_resets_failure_streak() {
    beginCase("re-initialising the poll logic clears a stale failure streak");
    NfcPollLogic p;
    p.begin(kPollTimings, 0);
    uint32_t t = 200;
    for (int i = 0; i < 5; ++i) {
        p.tick(t);
        p.sendFailed(t);
        t += 200;
    }
    check(p.consecutiveSendFailures() == 5, "streak reached the limit");
    p.begin(kPollTimings, t);
    check(p.consecutiveSendFailures() == 0, "begin clears the streak");
    check(p.phase() == NfcPollLogic::Phase::Idle, "back to Idle");
    check(!p.tick(t + 100), "retry interval restarts from begin");
}

void test_poll_zero_limit_disables_link_loss() {
    beginCase("a zero failure limit never reports a lost link");
    const NfcPollLogic::Timings noLoss{200, 120, 2000, 0};
    NfcPollLogic p;
    p.begin(noLoss, 0);
    uint32_t t = 200;
    for (int i = 0; i < 50; ++i) {
        p.tick(t);
        check(!p.sendFailed(t), "no link-loss reports when disabled");
        t += 200;
    }
}

void test_poll_results_ignored_outside_wait() {
    beginCase("results are ignored outside WaitResponse");
    NfcPollLogic p;
    p.begin(kPollTimings, 0);
    p.pollResult(1, 10);
    check(p.phase() == NfcPollLogic::Phase::Idle, "Idle ignores a stray result");
    p.sendFailed(10);
    check(p.phase() == NfcPollLogic::Phase::Idle, "sendFailed keeps Idle");
    check(!p.responseExpired(100000), "no budget outside WaitResponse");
}

void test_poll_across_millis_wraparound() {
    beginCase("the poll timers survive the millis() wraparound");
    NfcPollLogic p;
    const uint32_t nearMax = 0xFFFFFFFFu - 100u;
    p.begin(kPollTimings, nearMax);
    check(p.tick(nearMax + 200u), "poll due after the wrap");
    p.started(nearMax + 200u);
    p.pollResult(1, nearMax + 260u);
    check(!p.tick(nearMax + 2259u), "still cooling across the wrap");
    check(p.phase() == NfcPollLogic::Phase::Cooldown, "phase stays Cooldown");
    check(p.tick(nearMax + 2260u), "poll resumes across the wrap");
}

// ---- Access control --------------------------------------------------------

const NFCCard kCards[] = {
    {{0x71, 0xA1, 0x2A, 0x6D}, 4},
    {{0x04, 0x11, 0x22, 0x33, 0x44, 0x55, 0x66}, 7},
    {{0xAA, 0xBB, 0xCC, 0xDD, 0xEE, 0xFF, 0x00, 0x11, 0x22, 0x33}, 10},
};
const size_t kCardCount = sizeof(kCards) / sizeof(kCards[0]);

void test_authorized_cards() {
    beginCase("whitelisted UIDs of every valid length are accepted");
    AccessControl ac(kCards, kCardCount);
    const uint8_t uid4[] = {0x71, 0xA1, 0x2A, 0x6D};
    const uint8_t uid7[] = {0x04, 0x11, 0x22, 0x33, 0x44, 0x55, 0x66};
    const uint8_t uid10[] = {0xAA, 0xBB, 0xCC, 0xDD, 0xEE, 0xFF, 0x00, 0x11, 0x22, 0x33};
    check(ac.isAuthorized(uid4, 4), "4-byte UID accepted");
    check(ac.isAuthorized(uid7, 7), "7-byte UID accepted");
    // Regression: the whitelist struct used to hold only 7 bytes.
    check(ac.isAuthorized(uid10, 10), "10-byte UID accepted");
}

void test_rejected_cards() {
    beginCase("unknown or malformed UIDs are rejected");
    AccessControl ac(kCards, kCardCount);
    const uint8_t wrong[] = {0x71, 0xA1, 0x2A, 0x6E};
    const uint8_t prefixOnly[] = {0x71, 0xA1, 0x2A, 0x6D, 0x00, 0x00, 0x00};
    const uint8_t anyUid[] = {0x01, 0x02, 0x03, 0x04};
    check(!ac.isAuthorized(wrong, 4), "one wrong byte rejected");
    check(!ac.isAuthorized(prefixOnly, 7), "length mismatch rejected");
    check(!ac.isAuthorized(anyUid, 0), "zero length rejected");
    check(!ac.isAuthorized(nullptr, 4), "null pointer rejected");
    check(!ac.isAuthorized(anyUid, MAX_UID_LENGTH + 1), "oversized length rejected");
}

void test_empty_and_malformed_tables() {
    beginCase("empty whitelist denies everything; malformed entries are skipped");
    AccessControl empty(kCards, 0);
    const uint8_t uid4[] = {0x71, 0xA1, 0x2A, 0x6D};
    check(!empty.isAuthorized(uid4, 4), "empty table denies");

    const NFCCard malformed[] = {{{0x71, 0xA1, 0x2A, 0x6D}, MAX_UID_LENGTH + 5}};
    AccessControl bad(malformed, 1);
    check(!bad.isAuthorized(uid4, 4), "entry with impossible length ignored");
}

void test_firmware_whitelist_is_wired() {
    beginCase("the firmware's real whitelist is usable");
    AccessControl ac(authorizedCards, NUM_AUTHORIZED_CARDS);
    check(NUM_AUTHORIZED_CARDS > 0, "firmware whitelist is non-empty");
    check(ac.isAuthorized(authorizedCards[0].uid, authorizedCards[0].length),
          "first configured card is accepted");
}

void test_valid_uid_lengths() {
    beginCase("only 4/7/10 byte UID lengths are legal");
    check(isValidUidLength(4), "4 is valid");
    check(isValidUidLength(7), "7 is valid");
    check(isValidUidLength(10), "10 is valid");
    check(!isValidUidLength(0), "0 is invalid");
    check(!isValidUidLength(1), "1 is invalid");
    check(!isValidUidLength(3), "3 is invalid");
    check(!isValidUidLength(5), "5 is invalid");
    check(isValidUidLength(MAX_UID_LENGTH), "MAX_UID_LENGTH (10) is a legal size");
    check(!isValidUidLength(MAX_UID_LENGTH + 1), "oversized is invalid");
}

void test_inspect_card_table() {
    beginCase("card table self-check counts valid and malformed entries");
    const CardTableReport allGood = inspectCardTable(kCards, kCardCount);
    check(allGood.total == 3, "total counts every entry");
    check(allGood.valid == 3, "well-formed table reports 3 valid");
    check(allGood.invalid == 0, "well-formed table reports 0 invalid");

    const NFCCard malformed[] = {
        {{0x71, 0xA1, 0x2A, 0x6D}, 4},
        {{0x71, 0xA1, 0x2A, 0x6D}, 5},          // not a legal ISO14443A size
        {{0x71, 0xA1, 0x2A, 0x6D}, MAX_UID_LENGTH + 5},  // longer than the buffer
    };
    const CardTableReport mixed = inspectCardTable(malformed, 3);
    check(mixed.total == 3, "total still counts every entry");
    check(mixed.valid == 1, "only the legal entry counts as valid");
    check(mixed.invalid == 2, "both malformed entries are reported");

    const CardTableReport none = inspectCardTable(nullptr, 4);
    check(none.total == 0, "null table reports zero total");
    check(none.valid == 0, "null table reports zero valid");
    check(none.invalid == 0, "null table reports zero invalid");

    const CardTableReport empty = inspectCardTable(kCards, 0);
    check(empty.total == 0, "empty table reports zero total");
}

void test_invalid_uid_length_never_matches() {
    beginCase("a UID length that is not 4/7/10 is never matched");
    AccessControl ac(kCards, kCardCount);
    const uint8_t six[] = {0x71, 0xA1, 0x2A, 0x6D, 0x00, 0x00};
    check(!ac.isAuthorized(six, 6), "6-byte UID rejected even with matching prefix");
    check(!ac.isAuthorized(six, 5), "5-byte UID rejected");
}

// ---- Button press qualification --------------------------------------------

void test_button_short_press_is_ignored() {
    beginCase("a short press below the hold threshold never fires");
    ButtonPressLogic b;
    b.begin(150, 0);
    check(!b.update(true, 0), "press starts, no fire yet");
    check(!b.update(true, 100), "100ms hold, still below 150ms");
    check(!b.update(true, 149), "149ms hold, still below threshold");
    check(b.isHolding(), "still holding before the threshold");
    check(!b.hasFired(), "has not fired");
    check(!b.update(false, 150), "released before the threshold: no fire");
}

void test_button_long_press_fires_once() {
    beginCase("a press held for the threshold fires exactly once");
    ButtonPressLogic b;
    b.begin(150, 0);
    check(!b.update(true, 0), "press starts");
    check(!b.update(true, 149), "one millisecond short");
    check(b.update(true, 150), "fires at exactly the threshold");
    check(b.hasFired(), "fired latch set");
    check(!b.isHolding(), "no longer a pending press after firing");
    check(!b.update(true, 151), "does not fire twice on the next tick");
    check(!b.update(true, 5000), "never fires again while still held");
}

void test_button_release_rearms() {
    beginCase("releasing re-arms the button for the next press");
    ButtonPressLogic b;
    b.begin(150, 0);
    b.update(true, 0);
    check(b.update(true, 150), "first press fires");
    check(!b.update(false, 200), "release does not fire");
    check(!b.isHolding(), "not holding after release");
    check(!b.hasFired(), "fired latch cleared on release");
    check(!b.update(true, 300), "second press starts, no fire yet");
    check(b.update(true, 450), "second press fires after the threshold");
}

void test_button_long_hold_does_not_retrigger() {
    beginCase("holding the button past the threshold unlocks only once");
    ButtonPressLogic b;
    b.begin(150, 0);
    int fires = 0;
    for (uint32_t t = 0; t <= 3000; t += 10) {
        if (b.update(true, t)) {
            ++fires;
        }
    }
    check(fires == 1, "exactly one unlock from one continuous hold");
}

void test_button_chatter_never_fires() {
    beginCase("contact chatter shorter than the threshold never fires");
    ButtonPressLogic b;
    b.begin(150, 0);
    int fires = 0;
    for (uint32_t t = 0; t < 1000; t += 10) {
        // Bounce between pressed and released every 50ms.
        const bool pressed = ((t / 50) % 2) == 0;
        if (b.update(pressed, t)) {
            ++fires;
        }
    }
    check(fires == 0, "no unlock from chattering contacts");
}

void test_button_hold_across_millis_wraparound() {
    beginCase("the hold timer survives the millis() wraparound");
    const uint32_t base = 0xFFFFFF9Cu;  // wraps 100ms later
    ButtonPressLogic b;
    b.begin(150, base);
    check(!b.update(true, base), "press starts just before the wrap");
    check(!b.update(true, base + 100), "100ms later, still below threshold");
    check(b.update(true, base + 150), "fires 150ms later across the wrap");
}

void test_button_begin_resets_state() {
    beginCase("begin() clears a held press and the fired latch");
    ButtonPressLogic b;
    b.begin(150, 0);
    b.update(true, 0);
    check(b.update(true, 150), "fires before re-init");
    b.begin(150, 1000);
    check(!b.isHolding(), "not holding after re-init");
    check(!b.hasFired(), "fired latch cleared by re-init");
    check(!b.update(true, 1000), "a fresh press needs the full hold again");
    check(b.update(true, 1150), "fires after the full hold post-init");
}

}  // namespace

int main() {
    test_initial_state();
    test_unlock_then_open_then_close();
    test_door_reopens_during_confirmation();
    test_safety_timeout_when_door_never_opens();
    test_open_door_is_not_subject_to_safety_timeout();
    test_open_door_hard_cap();
    test_rearm_clears_open_timeout_flag();
    test_open_cap_across_millis_wraparound();
    test_rearm_restarts_safety_timeout();
    test_idle_and_locking_are_inert();
    test_millis_wraparound();
    test_poll_waits_for_retry_interval();
    test_poll_success_enters_cooldown();
    test_poll_no_card_retries_after_interval();
    test_poll_response_budget();
    test_poll_send_failure_retries_later();
    test_poll_consecutive_failures_mark_link_lost();
    test_poll_started_clears_failure_streak();
    test_poll_begin_resets_failure_streak();
    test_poll_zero_limit_disables_link_loss();
    test_poll_results_ignored_outside_wait();
    test_poll_across_millis_wraparound();
    test_authorized_cards();
    test_rejected_cards();
    test_empty_and_malformed_tables();
    test_firmware_whitelist_is_wired();
    test_valid_uid_lengths();
    test_inspect_card_table();
    test_invalid_uid_length_never_matches();
    test_button_short_press_is_ignored();
    test_button_long_press_fires_once();
    test_button_release_rearms();
    test_button_long_hold_does_not_retrigger();
    test_button_chatter_never_fires();
    test_button_hold_across_millis_wraparound();
    test_button_begin_resets_state();

    std::printf("\n%d checks, %d failures\n", g_checks, g_failures);
    if (g_failures == 0) {
        std::printf("ALL TESTS PASSED\n");
        return 0;
    }
    std::printf("TESTS FAILED\n");
    return 1;
}
