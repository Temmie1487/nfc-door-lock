#include "door_sensor.h"
#include "../config.h"

void DoorSensor::begin() {
    pinMode(config::MAGNET_PIN, INPUT_PULLUP);
    _rawState = digitalRead(config::MAGNET_PIN);
    _stableState = _rawState;
    _lastChangeTime = millis();
}

bool DoorSensor::isClosed() {
    const bool raw = digitalRead(config::MAGNET_PIN);
    const uint32_t now = millis();

    if (raw != _rawState) {
        _rawState = raw;
        _lastChangeTime = now;
    }

    if ((now - _lastChangeTime) >= config::DOOR_DEBOUNCE_MS) {
        _stableState = raw;
    }

    return _stableState;  // HIGH = closed, LOW = open
}
