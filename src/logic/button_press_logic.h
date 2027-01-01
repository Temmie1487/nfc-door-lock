#pragma once

#include <cstdint>

/**
 * Qualifies a debounced button level into a deliberate press — pure logic.
 *
 * The hardware layer only reports whether the (already debounced) button is
 * down; this class decides whether it stayed down long enough to count as an
 * intentional press. Thresholds and timestamps are injected, so the decision
 * can be unit-tested with a simulated clock.
 *
 * A press fires exactly once, on the tick where the hold time is reached. The
 * button must be released before another press can fire, so a finger resting
 * on the button or a loose wire chattering for a moment never unlocks twice.
 *
 *   released --pressed=true--> Holding --held >= holdMs--> Fired (once)
 *   any state --pressed=false--> released
 */
class ButtonPressLogic {
public:
    void begin(uint32_t holdMs, uint32_t nowMs);

    /**
     * Feeds the debounced button level for one loop iteration.
     * @return true exactly once, when the hold time is first reached.
     */
    bool update(bool pressed, uint32_t nowMs);

    /** True while the button is down but has not yet fired. */
    bool isHolding() const { return _pressed && !_fired; }

    /** True once this press has already produced its unlock. */
    bool hasFired() const { return _fired; }

private:
    uint32_t _holdMs = 0;
    uint32_t _pressStartMs = 0;
    bool _pressed = false;
    bool _fired = false;
};
