#pragma once

#include <Arduino.h>

class PN532Interface {
public:
    virtual ~PN532Interface() {}
    virtual void begin() = 0;
    virtual void wakeup() = 0;
    virtual int8_t writeCommand(const uint8_t *header, uint8_t hlen, const uint8_t *body = 0, uint8_t blen = 0) = 0;
    virtual int16_t readResponse(uint8_t buf[], uint8_t len, uint16_t timeout) = 0;

    /**
     * Non-blocking helpers used by the split read path. The defaults keep
     * other transports conservative: "no data buffered yet" and "nothing to
     * drain", so pollReadPassiveTargetID() simply keeps waiting.
     */
    virtual int available() { return 0; }
    virtual void drain() {}
};
