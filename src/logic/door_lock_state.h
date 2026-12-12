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
    };

    /** Enters Idle and stores the timing thresholds. */
    void begin(const Timings& timings, uint32_t nowMs);

    /** Energize request: (re)starts the unlock cycle from any state. */
    void triggerUnlock(uint32_t nowMs);

    /** Advances the machine; call periodically while isUnlocked() is true. */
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

private:
    State _state = State::Idle;
    Timings _timings{0, 0};
    uint32_t _unlockStartTime = 0;
    uint32_t _doorClosedStartTime = 0;
};
