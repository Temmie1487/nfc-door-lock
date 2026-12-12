#include "config.h"

// Add authorized cards here. The UID bytes are printed to the serial log
// whenever an unknown card is detected, e.g. {{0x04, 0x11, 0x22, 0x33}, 4}.
const NFCCard authorizedCards[] = {
    {{0x71, 0xA1, 0x2A, 0x6D}, 4},
};

const size_t NUM_AUTHORIZED_CARDS = sizeof(authorizedCards) / sizeof(authorizedCards[0]);
