#include "nfc.h"
#include "../config.h"
#include "logger.h"

void NfcReader::begin() {
    _serial.begin(115200, SERIAL_8N1, config::PN532_RX_PIN, config::PN532_TX_PIN);
    _nfc.begin();

    const uint32_t versiondata = _nfc.getFirmwareVersion();
    if (!versiondata) {
        Logger::println("[ERROR] PN532 not detected! Check HSU wiring and mode switch.");
        _available = false;
        return;
    }

    Logger::printf("[INIT] PN532 OK. Firmware: 0x%08lX\n", (unsigned long)versiondata);
    _nfc.SAMConfig();
    _available = true;
}

bool NfcReader::available() const {
    return _available;
}

bool NfcReader::readUid(uint8_t* uid, uint8_t* uidLength, uint16_t timeoutMs) {
    return _nfc.readPassiveTargetID(PN532_MIFARE_ISO14443A, uid, uidLength, timeoutMs);
}
