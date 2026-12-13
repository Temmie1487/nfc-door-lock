#include <Arduino.h>

#include "config.h"
#include "hardware/button.h"
#include "hardware/door_sensor.h"
#include "hardware/logger.h"
#include "hardware/nfc.h"
#include "hardware/relay.h"
#include "logic/access_control.h"
#include "logic/door_lock_state.h"

namespace {

Relay relay;
Button button;
DoorSensor doorSensor;
NfcReader nfc;
DoorLockState lockState;
AccessControl accessControl(authorizedCards, NUM_AUTHORIZED_CARDS);

uint32_t lastNfcAttemptMs = 0;
uint32_t nfcPollIntervalMs = config::NFC_RETRY_MS;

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
    if (!button.wasPressed()) {
        return;
    }
    Logger::println("[INPUT] Button pressed.");
    unlockDoor("button");
}

void handleNfc() {
    if (!nfc.available()) {
        return;
    }

    const uint32_t now = millis();
    if ((now - lastNfcAttemptMs) < nfcPollIntervalMs) {
        return;
    }
    lastNfcAttemptMs = now;

    uint8_t uid[MAX_UID_LENGTH] = {0};
    uint8_t uidLength = 0;
    if (!nfc.readUid(uid, &uidLength, config::NFC_READ_TIMEOUT_MS) || uidLength == 0) {
        // No card: poll again soon, but never block the loop back-to-back.
        nfcPollIntervalMs = config::NFC_RETRY_MS;
        return;
    }
    nfcPollIntervalMs = config::NFC_COOLDOWN_MS;

    logUid(uid, uidLength);

    if (accessControl.isAuthorized(uid, uidLength)) {
        Logger::println("[AUTH] >>> ACCESS GRANTED <<<");
        unlockDoor("NFC authorized card");
    } else {
        Logger::println("[AUTH] Access DENIED. Unknown card.");
    }
}

void handleLockState() {
    // Guard on state(), not isUnlocked(): Locking is not "unlocked", and the
    // lock action must still run even if it is ever deferred to a later loop.
    if (lockState.state() == DoorLockState::State::Idle) {
        return;
    }

    lockState.update(doorSensor.isClosed(), millis());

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

    const DoorLockState::Timings timings{
        config::DOOR_CLOSE_CONFIRM_MS,
        config::SAFE_TIMEOUT_MS,
        config::MAX_DOOR_OPEN_MS,
    };
    lockState.begin(timings);

    Logger::println("[INIT] GPIO configured.");
    Logger::printf("[INIT] Door sensor: %s\n", doorSensor.isClosed() ? "CLOSED" : "OPEN");
    Logger::printf("[INIT] Authorized cards: %u\n", (unsigned)NUM_AUTHORIZED_CARDS);
    Logger::println("[INIT] System ready.");
}

void loop() {
    nfc.service(millis());
    handleButton();
    handleNfc();
    handleLockState();
    delay(config::LOOP_IDLE_DELAY_MS);
}
