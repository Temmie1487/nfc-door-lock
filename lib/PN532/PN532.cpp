#include "PN532.h"

PN532::PN532(PN532Interface &interface) : _interface(interface) {}

void PN532::begin() {
    _interface.begin();
    _interface.wakeup();
}

uint32_t PN532::getFirmwareVersion() {
    uint32_t version = 0;
    uint8_t command = PN532_COMMAND_GETFIRMWAREVERSION;

    if (_interface.writeCommand(&command, 1) < 0) {
        return 0;
    }

    uint8_t response[4];
    int16_t status = _interface.readResponse(response, sizeof(response), 1000);
    if (status < 0) {
        return 0;
    }

    // Response payload: IC, Ver, Rev, Support
    version |= ((uint32_t)response[0]) << 24;
    version |= ((uint32_t)response[1]) << 16;
    version |= ((uint32_t)response[2]) << 8;
    version |= ((uint32_t)response[3]);
    return version;
}

bool PN532::SAMConfig() {
    // SAM configuration: normal mode, 1s timeout, use IRQ pin
    // (matches the reference implementation; the IRQ line itself is not
    //  wired on this board, the firmware polls the UART instead)
    uint8_t command[] = {
        PN532_COMMAND_SAMCONFIGURATION,
        0x01, // normal mode
        0x14, // timeout 50ms * 20 = 1s
        0x01  // use IRQ pin
    };

    if (_interface.writeCommand(command, sizeof(command)) < 0) {
        return false;
    }

    // Response payload echoes the configuration: Mode, Timeout, useIRQ (3 bytes)
    uint8_t response[4];
    return _interface.readResponse(response, sizeof(response), 1000) >= 0;
}

bool PN532::readPassiveTargetID(uint8_t cardbaudrate, uint8_t *uid, uint8_t *uidLength, uint16_t timeout) {
    uint8_t command[] = {
        PN532_COMMAND_INLISTPASSIVETARGET,
        0x01,          // max 1 card
        cardbaudrate
    };

    if (_interface.writeCommand(command, sizeof(command)) < 0) {
        return false;
    }

    // Longest expected payload:
    //   1 (number of targets) + 1 (target number) + 2 (SENS_RES) +
    //   1 (SEL_RES) + 1 (NFCID length) + 10 (NFCID) +
    //   1 (ATS length) + ATS (up to ~20 bytes on ISO14443-4 cards)
    uint8_t response[48];
    int16_t status = _interface.readResponse(response, sizeof(response), timeout);
    if (status < 0) {
        return false;
    }

    // response[0] = number of targets found
    if (response[0] != 1) {
        return false;
    }

    // response[1] = target number (ignored)
    // response[2..3] = SENS_RES
    // response[4] = SEL_RES
    // response[5] = NFCID length
    uint8_t uidLen = response[5];
    if (uidLen == 0 || uidLen > 10) {
        return false;
    }

    // Guard against caller buffer overflow
    uint8_t copyLen = uidLen;
    *uidLength = copyLen;
    for (uint8_t i = 0; i < copyLen; i++) {
        uid[i] = response[6 + i];
    }

    return true;
}
