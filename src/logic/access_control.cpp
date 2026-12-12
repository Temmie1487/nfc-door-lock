#include "access_control.h"

bool AccessControl::isAuthorized(const uint8_t* uid, uint8_t uidLength) const {
    if (uid == nullptr || uidLength == 0 || uidLength > MAX_UID_LENGTH) {
        return false;
    }

    for (size_t i = 0; i < _cardCount; ++i) {
        const NFCCard& card = _cards[i];
        if (card.length != uidLength || card.length > MAX_UID_LENGTH) {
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
