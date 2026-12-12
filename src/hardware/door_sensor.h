#pragma once

#include <Arduino.h>

class DoorSensor {
public:
    void begin();
    bool isClosed();

private:
    bool _rawState = HIGH;      // last sampled pin level
    bool _stableState = HIGH;   // debounced level, HIGH = door closed
    unsigned long _lastChangeTime = 0;
};
