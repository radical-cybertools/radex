#include "radex/detail/call_gate.hpp"

#include <catch2/catch_test_macros.hpp>

#include <chrono>
#include <ctime>
#include <future>
#include <optional>
#include <thread>
#include <vector>

using radex::detail::CallGate;
using namespace std::chrono_literals;
using Clock = CallGate::Clock;

namespace {

/// A call on a thread of its own: it enters the gate, notes when it got in,
/// and leaves when told to.
class Call {
  public:
    explicit Call(CallGate &gate) : got_in{in.get_future().share()} {
        thread = std::thread{[this, &gate, out = out.get_future()] {
            auto pass = gate.enter();
            in.set_value(Clock::now());
            out.wait();
        }};
    }
    Call(const Call &) = delete;
    Call &operator=(const Call &) = delete;
    ~Call() {
        leave();
        thread.join();
    }

    /// Whether the call is in the gate, waiting at most `wait` for it.
    bool in_within(Clock::duration wait) {
        return got_in.wait_for(wait) == std::future_status::ready;
    }
    Clock::time_point in_at() { return got_in.get(); }
    void leave() {
        if (!left) {
            out.set_value();
            left = true;
        }
    }

  private:
    std::promise<Clock::time_point> in;
    std::shared_future<Clock::time_point> got_in;
    std::promise<void> out;
    bool left = false;
    std::thread thread;
};

} // namespace

// In each test the gate is declared first and this thread's passes last, so
// that on a failed check the passes go first and the calls' threads can end.

TEST_CASE("A call waits while another call holds the only place",
          "[call-gate]") {
    CallGate gate{1, 10s};
    std::optional<Call> second;
    std::optional<CallGate::Pass> first{gate.enter()};
    second.emplace(gate);
    CHECK_FALSE(second->in_within(100ms));
    first.reset();
    CHECK(second->in_within(2s));
}

TEST_CASE("Two places let two calls in at once", "[call-gate]") {
    CallGate gate{2, 10s};
    std::optional<Call> second, third;
    std::optional<CallGate::Pass> first{gate.enter()};
    second.emplace(gate);
    CHECK(second->in_within(2s));
    third.emplace(gate);
    CHECK_FALSE(third->in_within(100ms));
    second->leave();
    CHECK(third->in_within(2s));
}

TEST_CASE("A call that has run for the age lets the next call in",
          "[call-gate]") {
    CallGate gate{1, 300ms};
    std::optional<Call> next;
    const auto start = Clock::now();
    std::optional<CallGate::Pass> slow{gate.enter()};
    next.emplace(gate);
    REQUIRE(next->in_within(3s));
    CHECK(next->in_at() - start >= 300ms);
}

TEST_CASE("A call that ran past the age frees no place when it returns",
          "[call-gate]") {
    CallGate gate{1, 1s};
    std::optional<Call> second, third;
    std::optional<CallGate::Pass> first{gate.enter()};
    second.emplace(gate);
    REQUIRE(second->in_within(3s)); // the first call is past the age
    third.emplace(gate);
    CHECK_FALSE(third->in_within(100ms));
    first.reset(); // the second call still holds the only place
    CHECK_FALSE(third->in_within(200ms));
    second->leave();
    CHECK(third->in_within(2s));
}

TEST_CASE("Calls get in in the order they arrived", "[call-gate]") {
    CallGate gate{1, 10s};
    std::optional<Call> b, c, d;
    std::optional<CallGate::Pass> a{gate.enter()};
    // Each call has 200 ms to reach the gate before the next one starts.
    b.emplace(gate);
    CHECK_FALSE(b->in_within(200ms));
    c.emplace(gate);
    CHECK_FALSE(c->in_within(200ms));
    d.emplace(gate);
    CHECK_FALSE(d->in_within(200ms));
    a.reset();
    CHECK(b->in_within(2s));
    CHECK_FALSE(c->in_within(50ms));
    b->leave();
    CHECK(c->in_within(2s));
    CHECK_FALSE(d->in_within(50ms));
    c->leave();
    CHECK(d->in_within(2s));
}

TEST_CASE("Calls in line stay asleep until it is their turn", "[call-gate]") {
    // Each call that gets in or leaves wakes the next in line only. Calls
    // that woke to find it is not their turn would take the CPUs the gate is
    // there to keep free: about 31 wake-ups per call here.
    constexpr int threads = 32;
    constexpr int rounds = 50;
    CallGate gate{1, 10s};
    const auto start = Clock::now();
    const std::clock_t cpu_start = std::clock();
    std::vector<std::thread> callers;
    for (int t = 0; t < threads; ++t) {
        callers.emplace_back([&gate] {
            for (int r = 0; r < rounds; ++r) {
                auto pass = gate.enter();
                std::this_thread::sleep_for(100us);
            }
        });
    }
    for (auto &caller : callers) {
        caller.join();
    }
    const double cpu_us =
        1e6 * static_cast<double>(std::clock() - cpu_start) / CLOCKS_PER_SEC;
    CHECK(cpu_us / (threads * rounds) < 50.0);
    // And no call missed its turn: one would sleep for the 10 s age.
    CHECK(Clock::now() - start < 5s);
}

TEST_CASE("With no places, every call gets in at once", "[call-gate]") {
    CallGate gate{0, 1ms};
    std::optional<Call> second;
    std::optional<CallGate::Pass> first{gate.enter()};
    second.emplace(gate);
    CHECK(second->in_within(2s));
}
