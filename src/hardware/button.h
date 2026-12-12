#pragma once

#include <Arduino.h>

class Button {
public:
    void begin();
    bool wasPressed();

private:
    bool _rawState = HIGH;      // last sampled pin level
    bool _stableState = HIGH;   // debounced level
    unsigned long _lastChangeTime = 0;
};
