#include "nfc.h"
#include "../config.h"
#include "logger.h"

void NfcReader::begin() {
    if (!_serialStarted) {
        _serial.begin(115200, SERIAL_8N1, config::PN532_RX_PIN, config::PN532_TX_PIN);
        _serialStarted = true;
    }
    _lastInitAttemptMs = millis();
    _available = tryInit();
}

bool NfcReader::tryInit() {
    _nfc.begin();

    const uint32_t versiondata = _nfc.getFirmwareVersion();
    if (!versiondata) {
        if (!_failureLogged) {
            Logger::println("[ERROR] PN532 not detected! Check HSU wiring and mode switch.");
            Logger::println("[INFO] Will retry every 5s; button unlock still works.");
            _failureLogged = true;
        }
        return false;
    }

    Logger::printf("[INIT] PN532 OK. Firmware: 0x%08lX\n", (unsigned long)versiondata);
    _nfc.SAMConfig();
    _failureLogged = false;
    return true;
}

void NfcReader::service(uint32_t nowMs) {
    if (_available) {
        return;
    }
    if ((nowMs - _lastInitAttemptMs) < config::NFC_INIT_RETRY_MS) {
        return;
    }
    _lastInitAttemptMs = nowMs;
    _available = tryInit();
    if (_available) {
        Logger::println("[INIT] PN532 recovered. Card reading resumed.");
    }
}

bool NfcReader::available() const {
    return _available;
}

bool NfcReader::readUid(uint8_t* uid, uint8_t* uidLength, uint16_t timeoutMs) {
    return _nfc.readPassiveTargetID(PN532_MIFARE_ISO14443A, uid, uidLength, timeoutMs);
}
