// Copyright 2026 Khalil Estell and the libhal contributors
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//      http://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.

#include <boost/ut.hpp>

import std;
import hal;

using namespace std::chrono_literals;
using namespace mp_units::si::unit_symbols;

namespace {
/// A single-threaded waiter that records every call made to it. block() and
/// block_for() consume a latched notification if one exists.
class recording_waiter : public hal::blocking_waiter
{
public:
  bool latched = false;
  int notify_count = 0;
  int block_count = 0;
  int clear_count = 0;
  std::vector<hal::time_duration> timeouts;
  std::vector<hal::time_duration> sleeps;

  /// Invoked from inside block()/block_for() to simulate an interrupt firing
  /// while the context is blocked.
  void (*on_block)(recording_waiter&) = nullptr;

private:
  void driver_notify() noexcept override
  {
    notify_count++;
    latched = true;
  }

  void driver_block() override
  {
    block_count++;
    if (on_block != nullptr) {
      on_block(*this);
    }
    latched = false;
  }

  time_point driver_now() override
  {
    return time_point{};
  }

  bool driver_block_until(time_point p_deadline) override
  {
    // Time stands still, so a deadline is as far away as its timeout
    timeouts.push_back(p_deadline.time_since_epoch());
    if (on_block != nullptr) {
      on_block(*this);
    }
    return std::exchange(latched, false);
  }

  void driver_sleep_for(hal::time_duration p_duration) override
  {
    sleeps.push_back(p_duration);
  }

  void driver_clear() noexcept override
  {
    clear_count++;
    latched = false;
  }
};

recording_waiter test_waiter;

hal::blocking_waiter& test_provider()
{
  return test_waiter;
}

/// Installs the test provider for the lifetime of a test and restores the
/// previous provider afterwards.
struct provider_guard
{
  provider_guard()
    : previous(hal::set_waiter_provider(&test_provider))
  {
    test_waiter = recording_waiter{};
  }

  ~provider_guard()
  {
    hal::set_waiter_provider(previous);
  }

  hal::waiter_provider previous;
};

/// A steady clock that advances one tick each time uptime() is read.
class stepping_clock : public hal::steady_clock
{
public:
  hal::hertz tick_frequency = 1 * MHz;
  hal::u64 ticks = 0;
  hal::u64 reads = 0;

private:
  hal::hertz driver_frequency() override
  {
    return tick_frequency;
  }

  hal::u64 driver_uptime() override
  {
    reads++;
    return ticks++;
  }
};

void waiter_provider_test() noexcept
{
  using namespace boost::ut;

  "set_waiter_provider() returns the previous provider"_test = []() {
    // Setup
    auto const original = hal::get_waiter_provider();

    // Exercise
    auto const previous = hal::set_waiter_provider(&test_provider);
    auto const installed = hal::get_waiter_provider();
    auto const restored_from = hal::set_waiter_provider(original);

    // Verify
    expect(previous == original);
    expect(installed == &test_provider);
    expect(restored_from == &test_provider);
    expect(hal::get_waiter_provider() == original);
  };

  "current_waiter() returns the provider's waiter"_test = []() {
    // Setup
    provider_guard guard;

    // Exercise
    auto& waiter = hal::current_waiter();

    // Verify
    expect(&waiter == static_cast<hal::blocking_waiter*>(&test_waiter));
  };

  "sleep_for() forwards to the current waiter"_test = []() {
    // Setup
    provider_guard guard;

    // Exercise
    hal::sleep_for(5ms);

    // Verify
    expect(that % 1 == test_waiter.sleeps.size());
    expect(test_waiter.sleeps.at(0) == 5ms);
    expect(that % 0 == test_waiter.block_count);
  };
}

void notifier_test() noexcept
{
  using namespace boost::ut;

  "notify() with no operation in progress does nothing"_test = []() {
    // Setup
    provider_guard guard;
    hal::notifier notifier;

    // Exercise
    notifier.notify();

    // Verify
    expect(that % 0 == test_waiter.notify_count);
  };

  "notify() reaches the waiter while a scope is active"_test = []() {
    // Setup
    provider_guard guard;
    hal::notifier notifier;
    hal::notifier::scope operation(notifier, hal::notifier::no_disarm{});

    // Exercise
    notifier.notify();

    // Verify
    expect(that % 1 == test_waiter.notify_count);
    expect(test_waiter.latched);
  };

  "scope destructor disarms, detaches, and clears the latch"_test = []() {
    // Setup
    provider_guard guard;
    hal::notifier notifier;
    int disarm_count = 0;

    // Exercise
    {
      hal::notifier::scope operation(
        notifier, [&disarm_count]() noexcept { disarm_count++; });
      notifier.notify();
    }
    notifier.notify();

    // Verify
    expect(that % 1 == disarm_count);
    expect(that % 1 == test_waiter.clear_count);
    expect(not test_waiter.latched);
    // The second notify happened after the scope ended and must not reach the
    // waiter.
    expect(that % 1 == test_waiter.notify_count);
  };

  "scope can be reused for back to back operations"_test = []() {
    // Setup
    provider_guard guard;
    hal::notifier notifier;

    // Exercise
    {
      hal::notifier::scope operation(notifier, hal::notifier::no_disarm{});
    }
    {
      hal::notifier::scope operation(notifier, hal::notifier::no_disarm{});
      notifier.notify();
    }

    // Verify
    expect(that % 1 == test_waiter.notify_count);
    expect(that % 2 == test_waiter.clear_count);
  };

  "scope::block() waits on the captured waiter"_test = []() {
    // Setup
    provider_guard guard;
    static hal::notifier notifier;
    static bool operation_done = false;
    operation_done = false;
    test_waiter.on_block = [](recording_waiter&) {
      // Simulate the ISR completing the operation while blocked
      operation_done = true;
      notifier.notify();
    };

    // Exercise
    {
      hal::notifier::scope operation(notifier, hal::notifier::no_disarm{});
      // NOLINTNEXTLINE(bugprone-infinite-loop): set by on_block via block()
      while (not operation_done) {
        operation.block();
      }
    }

    // Verify
    expect(that % 1 == test_waiter.block_count);
    expect(that % 1 == test_waiter.notify_count);
  };

  "scope::block_for() forwards the timeout and reports the result"_test = []() {
    // Setup
    provider_guard guard;
    hal::notifier notifier;
    hal::notifier::scope operation(notifier, hal::notifier::no_disarm{});

    // Exercise
    bool const timed_out = not operation.block_for(10ms);
    notifier.notify();
    bool const notified = operation.block_for(20ms);

    // Verify
    expect(timed_out);
    expect(notified);
    expect(that % 2 == test_waiter.timeouts.size());
    expect(test_waiter.timeouts.at(0) == 10ms);
    expect(test_waiter.timeouts.at(1) == 20ms);
  };
}

/// A waiter whose time only passes when the context waits or works.
class fake_time_waiter : public hal::blocking_waiter
{
public:
  /// How much time has passed
  hal::time_duration elapsed{ 0 };
  /// Notify each time this much time passes. Zero turns it off.
  hal::time_duration notify_period{ 0 };
  bool latched = false;

  /// Let time pass without waiting, as if the context did other work.
  void work(hal::time_duration p_duration)
  {
    for (auto const end = elapsed + p_duration; elapsed < end;) {
      tick();
    }
  }

private:
  void tick()
  {
    elapsed += 1ms;
    if ((notify_period != 0ms) and ((elapsed % notify_period) == 0ms)) {
      latched = true;
    }
  }

  void driver_notify() noexcept override
  {
    latched = true;
  }

  void driver_block() override
  {
    while (not latched) {
      tick();
    }
    latched = false;
  }

  time_point driver_now() override
  {
    return time_point(elapsed);
  }

  bool driver_block_until(time_point p_deadline) override
  {
    // Wake up well before a deadline that is too far away to count up to
    if (p_deadline == time_point::max()) {
      latched = true;
    }
    while (not latched and time_point(elapsed) < p_deadline) {
      tick();
    }
    return std::exchange(latched, false);
  }

  void driver_sleep_for(hal::time_duration p_duration) override
  {
    work(p_duration);
  }

  void driver_clear() noexcept override
  {
    latched = false;
  }
};

// A deadline is a plain value: it can be copied, and kept in a constant.
static_assert(sizeof(hal::blocking_waiter::time_point) == sizeof(hal::i64));
static_assert(std::is_trivially_copyable_v<hal::blocking_waiter::time_point>);

void deadline_test() noexcept
{
  using namespace boost::ut;

  "one deadline covers every notification"_test = []() {
    // Setup
    fake_time_waiter waiter;
    waiter.notify_period = 3ms;

    // Exercise
    auto const deadline = waiter.now() + 10ms;
    int wakeups = 0;
    while (waiter.block_until(deadline)) {
      wakeups++;
    }

    // Verify
    expect(that % 3 == wakeups);
    expect(waiter.elapsed == 10ms);
  };

  "work before block_until() counts toward the deadline"_test = []() {
    // Setup
    fake_time_waiter waiter;

    // Exercise
    auto const deadline = waiter.now() + 10ms;
    waiter.work(4ms);
    bool const notified = waiter.block_until(deadline);

    // Verify
    expect(not notified);
    expect(waiter.elapsed == 10ms);
  };

  "another wait in between counts toward the deadline"_test = []() {
    // Setup
    fake_time_waiter waiter;

    // Exercise
    auto const deadline = waiter.now() + 10ms;
    waiter.sleep_for(4ms);
    bool const slept_through = waiter.block_for(2ms);
    bool const notified = waiter.block_until(deadline);

    // Verify
    expect(not slept_through);
    expect(not notified);
    expect(waiter.elapsed == 10ms);
  };

  "a latched notification counts after the deadline"_test = []() {
    // Setup
    fake_time_waiter waiter;

    // Exercise
    auto const deadline = waiter.now() + 10ms;
    waiter.notify();
    waiter.work(15ms);
    bool const first = waiter.block_until(deadline);
    bool const second = waiter.block_until(deadline);

    // Verify
    expect(first);
    expect(not second);
    expect(waiter.elapsed == 15ms);
  };

  "block_for() without a condition uses the same functions"_test = []() {
    // Setup
    fake_time_waiter waiter;

    // Exercise
    bool const timed_out = not waiter.block_for(10ms);
    waiter.notify();
    bool const notified = waiter.block_for(10ms);

    // Verify
    expect(timed_out);
    expect(notified);
    expect(waiter.elapsed == 10ms);
  };

  "block_for() doesn't wait for a timeout that isn't positive"_test = []() {
    // Setup
    fake_time_waiter waiter;
    waiter.work(5ms);

    // Exercise
    bool const zero = waiter.block_for(0ms);
    bool const negative = waiter.block_for(-10ms);
    bool const lowest = waiter.block_for(hal::time_duration::min());

    // Verify
    expect(not zero);
    expect(not negative);
    expect(not lowest);
    expect(waiter.elapsed == 5ms);
  };

  "block_for() caps a timeout that doesn't fit"_test = []() {
    // Setup
    fake_time_waiter waiter;
    waiter.work(5ms);

    // Exercise
    // The waiter only notifies itself for the last deadline there is
    bool const notified = waiter.block_for(hal::time_duration::max());

    // Verify
    expect(notified);
  };

  "block_for() returns true once its condition is true"_test = []() {
    // Setup
    fake_time_waiter waiter;
    waiter.notify_period = 3ms;

    // Exercise
    bool const done =
      waiter.block_for(10ms, [&waiter]() { return waiter.elapsed >= 5ms; });

    // Verify
    expect(done);
    expect(waiter.elapsed == 6ms);
  };

  "block_for() times out while its condition stays false"_test = []() {
    // Setup
    fake_time_waiter waiter;
    waiter.notify_period = 3ms;

    // Exercise
    bool const done = waiter.block_for(10ms, []() { return false; });

    // Verify
    expect(not done);
    expect(waiter.elapsed == 10ms);
  };

  "block_for() checks its condition once more at the end"_test = []() {
    // Setup
    fake_time_waiter waiter;

    // Exercise
    bool const done =
      waiter.block_for(10ms, [&waiter]() { return waiter.elapsed >= 7ms; });

    // Verify
    expect(done);
    expect(waiter.elapsed == 10ms);
  };

  "a scope passes deadlines on to its waiter"_test = []() {
    // Setup
    static fake_time_waiter waiter;
    waiter.notify_period = 3ms;
    auto const previous = hal::set_waiter_provider(
      []() -> hal::blocking_waiter& { return waiter; });
    hal::notifier notifier;

    // Exercise
    bool notified = false;
    bool done = true;
    {
      hal::notifier::scope operation(notifier, hal::notifier::no_disarm{});
      auto const deadline = operation.now() + 10ms;
      notified = operation.block_until(deadline);
      done = operation.block_for(10ms, []() { return false; });
    }
    hal::set_waiter_provider(previous);

    // Verify
    expect(notified);
    expect(not done);
    // The first wait ends at the first notification, after 3 ms.
    expect(waiter.elapsed == 13ms);
  };
}

void busy_wait_test() noexcept
{
  using namespace boost::ut;

  "busy wait spins for the requested number of ticks"_test = []() {
    // Setup
    stepping_clock clock;  // 1 MHz: 1 tick per microsecond

    // Exercise
    hal::busy_wait_without_yielding_for(clock, 10us);

    // Verify
    // One read to capture the start, then reads until 10 ticks have passed.
    expect(that % 11 == clock.reads);
  };

  "busy wait rounds partial ticks up"_test = []() {
    // Setup
    stepping_clock clock;  // 1 MHz: 1 tick per microsecond

    // Exercise
    hal::busy_wait_without_yielding_for(clock, 1500ns);

    // Verify
    // 1.5 ticks rounds up to 2 ticks: one start read plus two waiting reads.
    expect(that % 3 == clock.reads);
  };

  "busy wait handles durations longer than a second"_test = []() {
    // Setup
    stepping_clock clock;
    clock.tick_frequency = 10 * Hz;

    // Exercise
    hal::busy_wait_without_yielding_for(clock, 2500ms);

    // Verify
    // 2.5 seconds at 10 Hz is 25 ticks.
    expect(that % 26 == clock.reads);
  };

  "busy wait with zero or negative duration returns immediately"_test = []() {
    // Setup
    stepping_clock clock;

    // Exercise
    hal::busy_wait_without_yielding_for(clock, 0ns);
    hal::busy_wait_without_yielding_for(clock, -5ms);

    // Verify
    expect(that % 0 == clock.reads);
  };
}
}  // namespace

int main()
{
  waiter_provider_test();
  notifier_test();
  deadline_test();
  busy_wait_test();
}
