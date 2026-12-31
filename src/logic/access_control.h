#pragma once

#include <cstddef>
#include <cstdint>

#include "../config.h"

/**
 * ISO14443A UIDs are 4, 7 or 10 bytes long. Anything else in the whitelist is
 * a configuration mistake and must never be matched.
 */
bool isValidUidLength(uint8_t uidLength);

/** Result of inspecting the configured whitelist for malformed entries. */
struct CardTableReport {
    size_t total = 0;    // entries present in the table
    size_t valid = 0;    // entries with a legal UID length
    size_t invalid = 0;  // entries that will be ignored
};

/**
 * Checks every whitelist entry without touching hardware or logging, so the
 * startup self-check and the desktop tests share the exact same rules.
 */
CardTableReport inspectCardTable(const NFCCard* cards, size_t cardCount);

/**
 * UID whitelist check — pure logic, no Arduino dependency.
 *
 * The card table is injected, so tests can supply their own fixtures without
 * touching the firmware's real whitelist.
 */
class AccessControl {
public:
    AccessControl(const NFCCard* cards, size_t cardCount)
        : _cards(cards), _cardCount(cardCount) {}

    /** Exact length + byte-for-byte UID match against the whitelist. */
    bool isAuthorized(const uint8_t* uid, uint8_t uidLength) const;

private:
    const NFCCard* _cards;
    size_t _cardCount;
};
