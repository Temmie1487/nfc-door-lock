#pragma once

#include <Arduino.h>

#include "PN532Interface.h"

#define PN532_HSU_READ_TIMEOUT (1000)

class PN532_HSU : public PN532Interface {
public:
    explicit PN532_HSU(HardwareSerial &serial);

    void begin() override;
    void wakeup() override;
    int8_t writeCommand(const uint8_t *header, uint8_t hlen, const uint8_t *body = 0, uint8_t blen = 0) override;
    int16_t readResponse(uint8_t buf[], uint8_t len, uint16_t timeout) override;

    /** Bytes currently waiting in the UART RX buffer (non-blocking). */
    int available() override;
    /** Discard any pending RX bytes (call after aborting a transaction). */
    void drain() override;

private:
    HardwareSerial *_serial;
    uint8_t command;

    int8_t readAckFrame();

    int8_t receive(uint8_t *buf, int len, uint16_t timeout = PN532_HSU_READ_TIMEOUT);
};
