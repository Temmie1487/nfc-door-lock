#include "access_control.h"

bool isValidUidLength(uint8_t uidLength) {
    // ISO14443A defines exactly these three UID sizes (single, double, triple).
    return uidLength == 4 || uidLength == 7 || uidLength == 10;
}

CardTableReport inspectCardTable(const NFCCard* cards, size_t cardCount) {
    CardTableReport report;
    if (cards == nullptr) {
        return report;
    }

    report.total = cardCount;
    for (size_t i = 0; i < cardCount; ++i) {
        if (isValidUidLength(cards[i].length)) {
            ++report.valid;
        } else {
            ++report.invalid;
        }
    }
    return report;
}

bool AccessControl::isAuthorized(const uint8_t* uid, uint8_t uidLength) const {
    if (uid == nullptr || !isValidUidLength(uidLength)) {
        return false;
    }

    for (size_t i = 0; i < _cardCount; ++i) {
        const NFCCard& card = _cards[i];
        if (card.length != uidLength) {
            continue;
        }

        bool match = true;
        for (uint8_t j = 0; j < uidLength; ++j) {
            if (uid[j] != card.uid[j]) {
                match = false;
                break;
            }
        }

        if (match) {
            return true;
        }
    }

    return false;
}
