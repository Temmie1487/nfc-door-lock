#pragma once

#include <Arduino.h>
#include <PN532_HSU.h>
#include <PN532.h>

#include "../config.h"
#include "../logic/nfc_poll_logic.h"

class NfcReader {
public:
    void begin();
    bool available() const;

    /**
     * Periodic maintenance:
     *  - while the PN532 is unavailable, retry the init sequence every
     *    config::NFC_INIT_RETRY_MS so a late-powered or re-connected module
     *    recovers without a board reset;
     *  - while healthy, drive the non-blocking poll loop.
     * Call once per loop; cheap when nothing is due.
     */
    void service(uint32_t nowMs);

    /**
     * Delivers the UID of a card read since the previous call.
     * @param uid output buffer, must be at least MAX_UID_LENGTH bytes
     * @param uidLength output: actual UID length (4, 7 or 10)
     * @return true when a UID was copied
     */
    bool takeUid(uint8_t* uid, uint8_t* uidLength);

    /**
     * Blocking single read, kept as a fallback. Not used by the firmware.
     */
    bool readUid(uint8_t* uid, uint8_t* uidLength, uint16_t timeoutMs);

private:
    bool tryInit();

    HardwareSerial _serial{2};
    PN532_HSU _hsu{_serial};
    PN532 _nfc{_hsu};
    NfcPollLogic _poll;

    bool _available = false;
    bool _serialStarted = false;
    bool _failureLogged = false;
    uint32_t _lastInitAttemptMs = 0;

    bool _hasPendingUid = false;
    uint8_t _pendingUid[MAX_UID_LENGTH] = {0};
    uint8_t _pendingUidLength = 0;
};
