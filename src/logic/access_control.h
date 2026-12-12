#pragma once

#include <cstddef>
#include <cstdint>

#include "../config.h"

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
