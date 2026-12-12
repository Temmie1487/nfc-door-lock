#include "relay.h"
#include "../config.h"

void Relay::begin() {
    pinMode(config::RELAY_PIN, OUTPUT);
    lock();  // fail-safe: always start locked
}

void Relay::unlock() {
    digitalWrite(config::RELAY_PIN, HIGH);
}

void Relay::lock() {
    digitalWrite(config::RELAY_PIN, LOW);
}
