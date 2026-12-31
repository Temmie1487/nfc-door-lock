#include "nfc_poll_logic.h"

void NfcPollLogic::begin(const Timings& timings, uint32_t nowMs) {
    _timings = timings;
    _phase = Phase::Idle;
    _lastAttemptMs = nowMs;
    _txnStartMs = 0;
    _cooldownStartMs = 0;
    _consecutiveSendFailures = 0;
}

bool NfcPollLogic::tick(uint32_t nowMs) {
    switch (_phase) {
    case Phase::Idle:
        if ((nowMs - _lastAttemptMs) >= _timings.retryIntervalMs) {
            _lastAttemptMs = nowMs;
            return true;
        }
        return false;

    case Phase::Cooldown:
        if ((nowMs - _cooldownStartMs) >= _timings.cooldownMs) {
            // Cooldown ended: a new poll may start immediately.
            _phase = Phase::Idle;
            _lastAttemptMs = nowMs - _timings.retryIntervalMs;
            return tick(nowMs);
        }
        return false;

    case Phase::WaitResponse:
    default:
        return false;
    }
}

void NfcPollLogic::started(uint32_t nowMs) {
    _phase = Phase::WaitResponse;
    _txnStartMs = nowMs;
    _consecutiveSendFailures = 0;
}

bool NfcPollLogic::sendFailed(uint32_t nowMs) {
    _phase = Phase::Idle;
    _lastAttemptMs = nowMs;
    if (_consecutiveSendFailures < 0xFFFFu) {
        ++_consecutiveSendFailures;
    }
    return _timings.sendFailureLimit > 0 &&
           _consecutiveSendFailures >= _timings.sendFailureLimit;
}

void NfcPollLogic::pollResult(int8_t result, uint32_t nowMs) {
    if (_phase != Phase::WaitResponse) {
        return;
    }
    if (result > 0) {
        _phase = Phase::Cooldown;
        _cooldownStartMs = nowMs;
    } else if (result < 0) {
        _phase = Phase::Idle;
        _lastAttemptMs = nowMs;
    }
    // result == 0: still waiting, nothing to change.
}

bool NfcPollLogic::responseExpired(uint32_t nowMs) const {
    return _phase == Phase::WaitResponse &&
           (nowMs - _txnStartMs) >= _timings.responseBudgetMs;
}

void NfcPollLogic::aborted(uint32_t nowMs) {
    _phase = Phase::Idle;
    _lastAttemptMs = nowMs;
}
