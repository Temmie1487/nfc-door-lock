#pragma once

#include <Arduino.h>
#include <PN532_HSU.h>
#include <PN532.h>

class NfcReader {
public:
    void begin();
    bool available() const;
    /**
     * Periodic maintenance: while the PN532 is unavailable, retry the init
     * sequence every config::NFC_INIT_RETRY_MS so a late-powered or
     * re-connected module recovers without a board reset.
     * Call once per loop; cheap (a millis comparison) when healthy.
     */
    void service(uint32_t nowMs);
    /**
     * Reads one ISO14443A target UID.
     * @param uid output buffer, must be at least 10 bytes
     * @param uidLength output: actual UID length (4, 7 or 10)
     * @param timeoutMs polling timeout in milliseconds
     */
    bool readUid(uint8_t* uid, uint8_t* uidLength, uint16_t timeoutMs);

private:
    bool tryInit();

    HardwareSerial _serial{2};
    PN532_HSU _hsu{_serial};
    PN532 _nfc{_hsu};
    bool _available = false;
    bool _serialStarted = false;
    bool _failureLogged = false;
    uint32_t _lastInitAttemptMs = 0;
};
