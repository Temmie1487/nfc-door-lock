#pragma once

#include <cstddef>
#include <cstdint>

// ---------------------------------------------------------------------------
// Pure C++ configuration.
//
// This header intentionally does NOT include Arduino.h: the logic layer
// (src/logic) depends only on the values declared here, which keeps it
// compilable and unit-testable on a desktop compiler.
// ---------------------------------------------------------------------------

namespace config {

// ---- Hardware pins --------------------------------------------------------
constexpr uint8_t RELAY_PIN = 13;     // HIGH = unlock, LOW = lock
constexpr uint8_t BUTTON_PIN = 4;     // LOW when pressed (INPUT_PULLUP)
constexpr uint8_t MAGNET_PIN = 27;    // HIGH = closed, LOW = open (INPUT_PULLUP)
constexpr uint8_t PN532_RX_PIN = 18;  // ESP32 RX <- PN532 TXD (UART2)
constexpr uint8_t PN532_TX_PIN = 19;  // ESP32 TX -> PN532 RXD (UART2)

// ---- Timing parameters (milliseconds) -------------------------------------
constexpr uint32_t DOOR_CLOSE_CONFIRM_MS = 2000;  // door must stay closed this long before locking
constexpr uint32_t SAFE_TIMEOUT_MS = 10000;       // max unlocked time if the door never opens
constexpr uint32_t MAX_DOOR_OPEN_MS = 60000;      // max energized time while the door stays open
constexpr uint32_t BUTTON_DEBOUNCE_MS = 50;
constexpr uint32_t BUTTON_HOLD_MS = 150;          // button must stay down this long to count as a press
constexpr uint32_t DOOR_DEBOUNCE_MS = 100;
constexpr uint32_t NFC_COOLDOWN_MS = 2000;        // min interval between two successful card reads
constexpr uint32_t NFC_RETRY_MS = 200;            // poll interval while no card is present
constexpr uint32_t NFC_READ_TIMEOUT_MS = 100;     // single card polling timeout
constexpr uint32_t NFC_INIT_RETRY_MS = 5000;      // re-init interval when PN532 is absent
constexpr uint32_t NFC_RESPONSE_BUDGET_MS = 120;  // max wait for one poll response frame
constexpr uint16_t NFC_LOST_THRESHOLD = 5;        // un-ACKed polls in a row before PN532 is "lost" (~1s)

// ---- Serial logging -------------------------------------------------------
constexpr uint32_t SERIAL_BAUD_RATE = 115200;

// ---- Loop pacing ----------------------------------------------------------
constexpr uint32_t LOOP_IDLE_DELAY_MS = 10;

}  // namespace config

// ---- Authorized cards ------------------------------------------------------

/** ISO14443A UIDs are 4, 7 or 10 bytes long. */
constexpr uint8_t MAX_UID_LENGTH = 10;

struct NFCCard {
    uint8_t uid[MAX_UID_LENGTH];
    uint8_t length;
};

// Defined in config.cpp (single definition, no per-translation-unit copies).
extern const NFCCard authorizedCards[];
extern const size_t NUM_AUTHORIZED_CARDS;
