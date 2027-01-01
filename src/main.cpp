#include <Arduino.h>

#include "config.h"
#include "hardware/button.h"
#include "hardware/door_sensor.h"
#include "hardware/logger.h"
#include "hardware/nfc.h"
#include "hardware/relay.h"
#include "logic/access_control.h"
#include "logic/button_press_logic.h"
#include "logic/door_lock_state.h"

namespace {

Relay relay;
Button button;
DoorSensor doorSensor;
NfcReader nfc;
DoorLockState lockState;
ButtonPressLogic buttonPress;
AccessControl accessControl(authorizedCards, NUM_AUTHORIZED_CARDS);

void unlockDoor(const char* reason) {
    relay.unlock();
    lockState.triggerUnlock(millis());
    Logger::printf("[ACTION] === UNLOCK === Relay ON (HIGH), reason: %s\n", reason);
}

void logUid(const uint8_t* uid, uint8_t uidLength) {
    Logger::printf("[INPUT] NFC card detected. Length=%d, UID=", uidLength);
    for (uint8_t i = 0; i < uidLength; ++i) {
        Logger::printf("%02X", uid[i]);
        if (i + 1 < uidLength) {
            Logger::print(":");
        }
    }
    Logger::println("");
}

void handleButton() {
    // Sample every loop so the debounce window always tracks the real pin.
    button.update();

    // Require the debounced button to stay down for BUTTON_HOLD_MS: a finger
    // brushing past, a loose wire or contact chatter no longer unlocks.
    if (!buttonPress.update(button.isPressed(), millis())) {
        return;
    }
    Logger::println("[INPUT] Button pressed.");
    unlockDoor("button");
}

void handleNfc() {
    // Throttling, response budget and cooldown live inside NfcReader; this
    // only consumes a UID when one has been read.
    uint8_t uid[MAX_UID_LENGTH] = {0};
    uint8_t uidLength = 0;
    if (!nfc.takeUid(uid, &uidLength) || uidLength == 0) {
        return;
    }

    logUid(uid, uidLength);

    if (accessControl.isAuthorized(uid, uidLength)) {
        Logger::println("[AUTH] >>> ACCESS GRANTED <<<");
        unlockDoor("NFC authorized card");
    } else {
        Logger::println("[AUTH] Access DENIED. Unknown card.");
    }
}

void handleLockState() {
    // Sample the sensor on every loop so its debounce window keeps tracking
    // the real door state even while Idle. Otherwise a stale level could be
    // reported for up to DOOR_DEBOUNCE_MS right after an unlock.
    const bool doorClosed = doorSensor.isClosed();

    // Guard on state(), not isUnlocked(): Locking is not "unlocked", and the
    // lock action must still run even if it is ever deferred to a later loop.
    if (lockState.state() == DoorLockState::State::Idle) {
        return;
    }

    lockState.update(doorClosed, millis());

    if (lockState.lockRequested()) {
        if (lockState.openTimedOut()) {
            Logger::println("[WARN] Door open over 60s, forced lock.");
        }
        Logger::println("[ACTION] === LOCK === Relay OFF (LOW)");
        relay.lock();
        lockState.reset();
    }
}

}  // namespace

void setup() {
    Logger::init();
    delay(500);

    Logger::println("");
    Logger::println("========================================");
    Logger::println("  NFC Smart Door Lock System (HSU Mode)");
    Logger::println("========================================");

    relay.begin();
    button.begin();
    doorSensor.begin();
    nfc.begin();
    buttonPress.begin(config::BUTTON_HOLD_MS, millis());

    const DoorLockState::Timings timings{
        config::DOOR_CLOSE_CONFIRM_MS,
        config::SAFE_TIMEOUT_MS,
        config::MAX_DOOR_OPEN_MS,
    };
    lockState.begin(timings);

    Logger::println("[INIT] GPIO configured.");
    Logger::printf("[INIT] Door sensor: %s\n", doorSensor.isClosed() ? "CLOSED" : "OPEN");

    // Startup self-check of the card whitelist: a typo in config.cpp (a length
    // that is not 4/7/10, or an empty table) otherwise fails silently and the
    // lock simply never opens for that card.
    const CardTableReport report = inspectCardTable(authorizedCards, NUM_AUTHORIZED_CARDS);
    if (report.total == 0) {
        Logger::println("[WARN] Card whitelist is EMPTY. No card will unlock the door.");
    }
    Logger::printf("[INIT] Authorized cards: %u (valid %u, ignored %u)\n",
                   (unsigned)report.total,
                   (unsigned)report.valid,
                   (unsigned)report.invalid);
    if (report.invalid > 0) {
        for (size_t i = 0; i < NUM_AUTHORIZED_CARDS; ++i) {
            if (!isValidUidLength(authorizedCards[i].length)) {
                Logger::printf("[WARN] Card #%u has invalid UID length %u (must be 4, 7 or 10). Entry ignored.\n",
                               (unsigned)i,
                               (unsigned)authorizedCards[i].length);
            }
        }
    }

    // Subscribe the Arduino loop task to the hardware task watchdog
    // (CONFIG_ESP_TASK_WDT_TIMEOUT_S = 5, panic on timeout). The core
    // resets the timer once per loop(); a hung loop() therefore reboots
    // the board instead of leaving the lock frozen mid-state. Worst-case
    // single pass is ~1s (PN532 firmware probe timeout), well inside 5s.
    enableLoopWDT();
    Logger::println("[INIT] Loop watchdog enabled (5s).");
    Logger::println("[INIT] System ready.");
}

void loop() {
    nfc.service(millis());
    handleButton();
    handleNfc();
    handleLockState();
    delay(config::LOOP_IDLE_DELAY_MS);
}
