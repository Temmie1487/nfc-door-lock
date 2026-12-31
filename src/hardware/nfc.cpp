#include "nfc.h"
#include "../config.h"
#include "logger.h"

namespace {

NfcPollLogic::Timings pollTimings() {
    return NfcPollLogic::Timings{
        config::NFC_RETRY_MS,
        config::NFC_RESPONSE_BUDGET_MS,
        config::NFC_COOLDOWN_MS,
        config::NFC_LOST_THRESHOLD,
    };
}

}  // namespace

void NfcReader::begin() {
    if (!_serialStarted) {
        _serial.begin(115200, SERIAL_8N1, config::PN532_RX_PIN, config::PN532_TX_PIN);
        _serialStarted = true;
    }

    _poll.begin(pollTimings(), millis());

    _lastInitAttemptMs = millis();
    _available = tryInit();
}

bool NfcReader::tryInit() {
    _nfc.begin();

    const uint32_t versiondata = _nfc.getFirmwareVersion();
    if (!versiondata) {
        if (!_failureLogged) {
            Logger::println("[ERROR] PN532 not detected! Check HSU wiring and mode switch.");
            Logger::println("[INFO] Will retry every 5s; button unlock still works.");
            _failureLogged = true;
        }
        return false;
    }

    Logger::printf("[INIT] PN532 OK. Firmware: 0x%08lX\n", (unsigned long)versiondata);
    _nfc.SAMConfig();
    _failureLogged = false;
    return true;
}

void NfcReader::service(uint32_t nowMs) {
    if (!_available) {
        if ((nowMs - _lastInitAttemptMs) < config::NFC_INIT_RETRY_MS) {
            return;
        }
        _lastInitAttemptMs = nowMs;
        _available = tryInit();
        if (_available) {
            Logger::println("[INIT] PN532 recovered. Card reading resumed.");
            _poll.begin(pollTimings(), nowMs);
        }
        return;
    }

    // Healthy: drive the non-blocking poll state machine.
    switch (_poll.phase()) {
    case NfcPollLogic::Phase::Idle:
    case NfcPollLogic::Phase::Cooldown:
        // A Cooldown that has elapsed rolls straight into Idle inside tick()
        // and reports "poll now", so both phases share this branch.
        if (_poll.tick(nowMs)) {
            // Starts the transaction; waits for the ACK only (<=10ms).
            if (_nfc.startReadPassiveTargetID(PN532_MIFARE_ISO14443A)) {
                _poll.started(nowMs);
            } else if (_poll.sendFailed(nowMs)) {
                // Repeated un-ACKed polls mean the module stopped talking
                // (unplugged, browned out, wedged). Demote it so the 5s
                // re-init path above takes over and can bring it back.
                _available = false;
                _failureLogged = false;
                _lastInitAttemptMs = nowMs;
                _hsu.drain();
                Logger::println("[ERROR] PN532 lost (no ACK). Retrying every 5s; button unlock still works.");
            }
        }
        break;

    case NfcPollLogic::Phase::WaitResponse: {
        uint8_t uid[MAX_UID_LENGTH] = {0};
        uint8_t uidLength = 0;
        const int8_t result = _nfc.pollReadPassiveTargetID(uid, &uidLength);
        if (result > 0) {
            for (uint8_t i = 0; i < uidLength; ++i) {
                _pendingUid[i] = uid[i];
            }
            _pendingUidLength = uidLength;
            _hasPendingUid = true;
            _poll.pollResult(1, nowMs);
        } else if (result < 0) {
            _poll.pollResult(-1, nowMs);
        } else if (_poll.responseExpired(nowMs)) {
            // Abandon the in-flight transaction and clear late bytes so the
            // next poll cannot read a stale frame.
            _hsu.drain();
            _poll.aborted(nowMs);
        }
        break;
    }

    default:
        break;
    }
}

bool NfcReader::available() const {
    return _available;
}

bool NfcReader::takeUid(uint8_t* uid, uint8_t* uidLength) {
    if (!_hasPendingUid) {
        return false;
    }
    for (uint8_t i = 0; i < _pendingUidLength; ++i) {
        uid[i] = _pendingUid[i];
    }
    *uidLength = _pendingUidLength;
    _hasPendingUid = false;
    _pendingUidLength = 0;
    return true;
}

bool NfcReader::readUid(uint8_t* uid, uint8_t* uidLength, uint16_t timeoutMs) {
    return _nfc.readPassiveTargetID(PN532_MIFARE_ISO14443A, uid, uidLength, timeoutMs);
}
