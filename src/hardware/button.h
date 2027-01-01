#pragma once

#include <Arduino.h>

/**
 * Debounced button reader.
 *
 * update() must be called on every loop iteration; it samples the pin and
 * only accepts a new level after it has been stable for BUTTON_DEBOUNCE_MS.
 * isPressed() then reports that debounced level (true = button is down).
 * Deciding whether the press is deliberate is the logic layer's job
 * (see logic/button_press_logic.h).
 */
class Button {
public:
    void begin();
    void update();
    bool isPressed() const;

private:
    bool _rawState = HIGH;      // last sampled pin level
    bool _stableState = HIGH;   // debounced level
    unsigned long _lastChangeTime = 0;
};
