#include "relay.h"
#include "../config.h"

void Relay::begin() {
    // Fail-safe: preset the pin low before it becomes an output, so the relay
    // never sees a HIGH glitch during boot/reset.
    digitalWrite(config::RELAY_PIN, LOW);
    pinMode(config::RELAY_PIN, OUTPUT);
    lock();  // fail-safe: always start locked
}

void Relay::unlock() {
    digitalWrite(config::RELAY_PIN, HIGH);
}

void Relay::lock() {
    digitalWrite(config::RELAY_PIN, LOW);
}
