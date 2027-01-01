#include "button_press_logic.h"

void ButtonPressLogic::begin(uint32_t holdMs, uint32_t nowMs) {
    _holdMs = holdMs;
    _pressed = false;
    _fired = false;
    _pressStartMs = nowMs;
}

bool ButtonPressLogic::update(bool pressed, uint32_t nowMs) {
    if (!pressed) {
        // Released: arm the next press and drop the fired latch.
        _pressed = false;
        _fired = false;
        return false;
    }

    if (!_pressed) {
        // Rising edge of the debounced level: start timing this press.
        _pressed = true;
        _fired = false;
        _pressStartMs = nowMs;
    }

    if (!_fired && (nowMs - _pressStartMs) >= _holdMs) {
        _fired = true;
        return true;
    }

    return false;
}
