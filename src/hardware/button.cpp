#include "button.h"
#include "../config.h"

void Button::begin() {
    pinMode(config::BUTTON_PIN, INPUT_PULLUP);
    _rawState = digitalRead(config::BUTTON_PIN);
    _stableState = _rawState;
    _lastChangeTime = millis();
}

void Button::update() {
    const bool raw = digitalRead(config::BUTTON_PIN);
    const uint32_t now = millis();

    // Restart the debounce window only on an actual level change.
    if (raw != _rawState) {
        _rawState = raw;
        _lastChangeTime = now;
    }

    // Accept the new level only after it has been stable long enough.
    if ((now - _lastChangeTime) >= config::BUTTON_DEBOUNCE_MS) {
        _stableState = raw;
    }
}

bool Button::isPressed() const {
    return _stableState == LOW;  // active low (INPUT_PULLUP)
}
