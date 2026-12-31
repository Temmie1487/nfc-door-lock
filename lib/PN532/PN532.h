#pragma once

#include <Arduino.h>
#include "PN532Interface.h"

#define PN532_PREAMBLE 0x00
#define PN532_STARTCODE1 0x00
#define PN532_STARTCODE2 0xFF
#define PN532_HOSTTOPN532 0xD4
#define PN532_PN532TOHOST 0xD5
#define PN532_POSTAMBLE 0x00

/** Error codes are NEGATIVE; success returns a non-negative payload length. */
#define PN532_TIMEOUT (-1)
#define PN532_INVALID_FRAME (-2)
#define PN532_NO_SPACE (-3)
#define PN532_INVALID_ACK (-4)
#define PN532_ACK_WAIT_TIME 0x0A

/** Command codes (see PN532 user manual) */
#define PN532_COMMAND_GETFIRMWAREVERSION (0x02)
#define PN532_COMMAND_SAMCONFIGURATION (0x14)
#define PN532_COMMAND_INLISTPASSIVETARGET (0x4A)

#define PN532_MIFARE_ISO14443A 0x00

class PN532 {
public:
    explicit PN532(PN532Interface &interface);
    void begin();
    uint32_t getFirmwareVersion();
    bool SAMConfig();
    bool readPassiveTargetID(uint8_t cardbaudrate, uint8_t *uid, uint8_t *uidLength, uint16_t timeout = 1000);

    /**
     * Non-blocking card read, split into two phases:
     * startReadPassiveTargetID() sends InListPassiveTarget (waits only for the
     * ACK, <= PN532_ACK_WAIT_TIME ms); pollReadPassiveTargetID() then checks
     * for the response without blocking. The caller owns the overall budget.
     */
    bool startReadPassiveTargetID(uint8_t cardbaudrate);
    /** @return 1 = UID ready, 0 = keep waiting, -1 = no card / bad frame. */
    int8_t pollReadPassiveTargetID(uint8_t *uid, uint8_t *uidLength);

private:
    PN532Interface &_interface;
};
