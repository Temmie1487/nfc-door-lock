#pragma once

#include <cstdint>

/**
 * Door lock state machine — pure logic, no Arduino dependency.
 *
 * All timing is supplied by the caller (timestamp arguments) and the timing
 * thresholds are injected through begin(), so the machine can be driven by a
 * simulated clock in unit tests.
 *
 * State flow:
 *   Idle --triggerUnlock--> Unlocked
 *   Unlocked --door opens--> DoorOpened
 *   Unlocked --safety timeout (door never opened)--> Locking
 *   DoorOpened --door closes--> DoorClosedConfirm
 *   DoorOpened --open too long (maxDoorOpenMs)--> Locking (openTimedOut)
 *   DoorClosedConfirm --closed long enough--> Locking
 *   DoorClosedConfirm --door reopens--> DoorOpened
 *   Locking --reset()--> Idle   (caller de-energizes the relay)
 */
class DoorLockState {
public:
    enum class State : uint8_t {
        Idle,
        Unlocked,
        DoorOpened,
        DoorClosedConfirm,
        Locking
    };

    struct Timings {
        uint32_t doorCloseConfirmMs;
        uint32_t safeTimeoutMs;
        uint32_t maxDoorOpenMs;
    };

    /** Enters Idle and stores the timing thresholds. */
    void begin(const Timings& timings);

    /** Energize request: (re)starts the unlock cycle from any state. */
    void triggerUnlock(uint32_t nowMs);

    /** Advances the machine; call periodically while state() != Idle. */
    void update(bool doorIsClosed, uint32_t nowMs);

    /** Returns to Idle after the caller has de-energized the relay. */
    void reset();

    State state() const { return _state; }

    /** True while the relay must stay energized. */
    bool isUnlocked() const {
        return _state == State::Unlocked ||
               _state == State::DoorOpened ||
               _state == State::DoorClosedConfirm;
    }

    /** True once the machine requests locking (terminal until reset()). */
    bool lockRequested() const { return _state == State::Locking; }

    /** True when the pending lock request was forced by the open-door limit. */
    bool openTimedOut() const { return _openTimedOut; }

private:
    State _state = State::Idle;
    Timings _timings{0, 0, 0};
    uint32_t _unlockStartTime = 0;
    uint32_t _doorClosedStartTime = 0;
    bool _openTimedOut = false;
};
