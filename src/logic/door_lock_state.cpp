#include "door_lock_state.h"

void DoorLockState::begin(const Timings& timings) {
    _timings = timings;
    reset();
}

void DoorLockState::triggerUnlock(uint32_t nowMs) {
    // Re-arming is allowed from any state: swiping a card or pressing the
    // button again simply restarts the safety timeout.
    _state = State::Unlocked;
    _unlockStartTime = nowMs;
    _doorClosedStartTime = 0;
    _openTimedOut = false;
}

void DoorLockState::update(bool doorIsClosed, uint32_t nowMs) {
    switch (_state) {
    case State::Unlocked:
        if (!doorIsClosed) {
            _state = State::DoorOpened;
        } else if ((nowMs - _unlockStartTime) >= _timings.safeTimeoutMs) {
            _state = State::Locking;
        }
        break;

    case State::DoorOpened:
        if (doorIsClosed) {
            _doorClosedStartTime = nowMs;
            _state = State::DoorClosedConfirm;
        } else if ((nowMs - _unlockStartTime) >= _timings.maxDoorOpenMs) {
            // Hard cap on total energized time: a door held open (or a sensor
            // stuck reading "open") must not keep the relay on forever.
            _openTimedOut = true;
            _state = State::Locking;
        }
        break;

    case State::DoorClosedConfirm:
        if (!doorIsClosed) {
            // Door bounced open again: wait for a real close.
            _state = State::DoorOpened;
        } else if ((nowMs - _doorClosedStartTime) >= _timings.doorCloseConfirmMs) {
            _state = State::Locking;
        }
        break;

    case State::Idle:
    case State::Locking:
    default:
        break;
    }
}

void DoorLockState::reset() {
    _state = State::Idle;
    _unlockStartTime = 0;
    _doorClosedStartTime = 0;
    _openTimedOut = false;
}
