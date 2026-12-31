#pragma once

#include <cstdint>

/**
 * Phase bookkeeping for the non-blocking NFC poll loop — pure logic.
 *
 * The hardware layer owns the UART; this class only decides when a new
 * InListPassiveTarget should go out, how long to wait for its response, and
 * when the post-read cooldown ends. Thresholds and timestamps are injected so
 * the decisions can be unit-tested with a simulated clock.
 *
 * Phase flow:
 *   Idle --tick() after retryIntervalMs--> caller sends the poll command
 *   Idle --started()--> WaitResponse
 *   WaitResponse --pollResult(1)--> Cooldown      (uid captured)
 *   WaitResponse --pollResult(-1)--> Idle         (no card / bad frame)
 *   WaitResponse --responseExpired()--> caller drains, then aborted()--> Idle
 *   Cooldown --cooldownMs elapsed--> Idle         (next poll may start at once)
 */
class NfcPollLogic {
public:
    enum class Phase : uint8_t { Idle, WaitResponse, Cooldown };

    struct Timings {
        uint32_t retryIntervalMs;   // gap between polls when no card is seen
        uint32_t responseBudgetMs;  // max wait for one response frame
        uint32_t cooldownMs;        // pause after a successful read
        uint16_t sendFailureLimit;  // consecutive un-ACKed polls before "link lost"
    };

    void begin(const Timings& timings, uint32_t nowMs);

    Phase phase() const { return _phase; }

    /** Advances timers; true means the caller should start a poll right now. */
    bool tick(uint32_t nowMs);

    /** The poll command was sent (ACK received): Idle -> WaitResponse. */
    void started(uint32_t nowMs);

    /**
     * The poll command was not acknowledged: stays Idle, retry timer restarts.
     * @return true once sendFailureLimit consecutive failures were seen, i.e.
     *         the PN532 stopped talking (unplugged, browned out, wedged).
     *         A successful started() clears the streak.
     */
    bool sendFailed(uint32_t nowMs);

    /** How many polls in a row went un-ACKed (0 right after a success). */
    uint16_t consecutiveSendFailures() const { return _consecutiveSendFailures; }

    /**
     * Reports a poll result while in WaitResponse:
     *    1 -> UID ready            (moves to Cooldown)
     *    0 -> nothing yet          (no change)
     *   -1 -> no card / bad frame  (back to Idle)
     */
    void pollResult(int8_t result, uint32_t nowMs);

    /** True when the in-flight transaction exceeded its response budget. */
    bool responseExpired(uint32_t nowMs) const;

    /** The caller aborted the transaction: back to Idle, retry timer restarts. */
    void aborted(uint32_t nowMs);

private:
    Phase _phase = Phase::Idle;
    Timings _timings{0, 0, 0, 0};
    uint32_t _lastAttemptMs = 0;
    uint32_t _txnStartMs = 0;
    uint32_t _cooldownStartMs = 0;
    uint16_t _consecutiveSendFailures = 0;
};
