#ifndef __RADEX_DETAIL_CALL_GATE_HPP__
#define __RADEX_DETAIL_CALL_GATE_HPP__

#include <algorithm>
#include <array>
#include <chrono>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <mutex>
#include <utility>
#include <vector>

namespace radex::detail {

/// Lets calls in a few at a time, in the order they arrive.
///
/// A call holds one of the gate's places while it is young. Once it has run
/// for the gate's age it gives its place up and goes on outside the count.
/// So calls that return quickly run at most `slots` at a time, while a call
/// that waits (for a server that does not answer, or for a key nobody has
/// written yet) holds the others back for the age at most. A gate with no
/// places lets every call in at once.
class CallGate {
  public:
    using Clock = std::chrono::steady_clock;

    CallGate(std::size_t slots, Clock::duration age) : slots{slots}, age{age} {}
    CallGate(const CallGate &) = delete;
    CallGate &operator=(const CallGate &) = delete;

    /// A call's place in the gate, given back when the pass goes.
    class Pass {
      public:
        Pass(Pass &&other) noexcept
            : gate{std::exchange(other.gate, nullptr)}, ticket{other.ticket} {}
        Pass(const Pass &) = delete;
        Pass &operator=(const Pass &) = delete;
        Pass &operator=(Pass &&) = delete;
        ~Pass() {
            if (gate != nullptr) {
                gate->leave(ticket);
            }
        }

      private:
        friend class CallGate;
        Pass(CallGate *gate, std::uint64_t ticket)
            : gate{gate}, ticket{ticket} {}

        CallGate *gate;
        std::uint64_t ticket;
    };

    /// Wait until every call that arrived earlier is in and a place is free:
    /// a call holding one left, or ran for the age.
    [[nodiscard]] Pass enter() {
        if (slots == 0) {
            return Pass{nullptr, 0};
        }
        std::unique_lock<std::mutex> lock{mutex};
        const std::uint64_t ticket = next_ticket++;
        std::condition_variable &my_turn = turn(ticket);
        for (;;) {
            forget_old(Clock::now());
            if (ticket == serving && young.size() < slots) {
                break;
            }
            if (ticket == serving) {
                // First in line: a place frees when a call leaves or ages.
                my_turn.wait_until(lock, oldest() + age);
            } else {
                my_turn.wait(lock);
            }
        }
        // The next in line may get a place too, or must start waiting for
        // one to age. It wakes once this call holds its place.
        ++serving;
        turn(serving).notify_all();
        young.emplace_back(ticket, Clock::now());
        return Pass{this, ticket};
    }

  private:
    void leave(std::uint64_t ticket) noexcept {
        std::lock_guard<std::mutex> lock{mutex};
        auto call = std::find_if(young.begin(), young.end(),
                                 [&](auto &c) { return c.first == ticket; });
        // A call that aged out gave its place up already.
        if (call != young.end()) {
            young.erase(call);
            turn(serving).notify_all(); // the first in line
        }
    }

    /// Where the call with `ticket` waits for its turn. Waking only the
    /// calls whose turn may have come keeps the others asleep: with fewer
    /// calls in line than `turns`, each wake-up reaches one call.
    std::condition_variable &turn(std::uint64_t ticket) {
        return turns[ticket % turns.size()];
    }

    void forget_old(Clock::time_point now) {
        young.erase(
            std::remove_if(young.begin(), young.end(),
                           [&](auto &c) { return now - c.second >= age; }),
            young.end());
    }

    Clock::time_point oldest() const {
        return std::min_element(
                   young.begin(), young.end(),
                   [](auto &a, auto &b) { return a.second < b.second; })
            ->second;
    }

    const std::size_t slots;
    const Clock::duration age;
    std::mutex mutex;
    std::array<std::condition_variable, 64> turns;
    std::uint64_t next_ticket = 0; // the next call to arrive
    std::uint64_t serving = 0;     // the first call in line
    /// The calls holding a place, with when they got it.
    std::vector<std::pair<std::uint64_t, Clock::time_point>> young;
};

} // namespace radex::detail

#endif
