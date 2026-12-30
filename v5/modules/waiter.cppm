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

export module hal:waiter;

import std;

import :functional;
import :units;
import :steady_clock;

namespace hal::inline v5 {
/**
 * @brief Pauses the code that calls it, until a notification arrives or time
 * has passed.
 *
 * A notification ends a wait. It usually comes from an interrupt, and means
 * that the hardware might have finished. If it arrives while nothing is
 * waiting, it's kept, and the next wait returns immediately. Only one is kept,
 * however many arrive.
 *
 * | To wait for                           | Use                         |
 * | ------------------------------------- | --------------------------- |
 * | An amount of time                     | `sleep_for()`               |
 * | A notification                        | `wait()`                    |
 * | A notification, with a time limit     | `wait_for(time)`            |
 * | An event, such as a finished transfer | `wait_for(time, condition)` |
 * | Several steps that share one deadline | `now()` and `wait_until()`  |
 *
 * Most code doesn't use a waiter directly:
 *
 * - **Applications** call `hal::sleep_for()`.
 * - **Drivers** that wait for hardware use a `hal::notifier`. Its
 *   `hal::notifier::scope` has the same functions as this class, and passes
 *   notifications from the interrupt to the code that waits.
 *
 * Each context of execution, such as the main loop, a thread or a fiber, has
 * one waiter. `hal::current_waiter()` returns the waiter of the context that
 * calls it. What a wait does depends on the implementation. For example, a
 * bare-metal waiter puts the CPU to sleep, and an RTOS waiter yields the
 * thread, so that another one can run.
 *
 * # Lifetime
 *
 * A waiter must have static lifetime, or live for as long as the application
 * that uses it. An interrupt can still notify a waiter after the operation that
 * started the interrupt has ended, so a waiter must never be destroyed while a
 * notifier could still reach it.
 *
 * # Timing granularity
 *
 * The implementation determines the resolution of the time duration. For
 * example, an RTOS waiter might only be able to wait in steps of 1 ms.
 *
 * Durations are always rounded up, so a wait for 2.5 ms then takes 3 ms. A
 * timeout never ends early, because that could fail an operation that would
 * have finished in time. It can end late, for example if another thread or an
 * interrupt is running when the time is up.
 *
 * # Interrupt context
 *
 * @pre Only `notify()` is called from an interrupt. Every other function has to
 * be called by the context that the waiter belongs to. Implementations are
 * encouraged to detect a violation and terminate.
 */
export class waiter
{
public:
  /**
   * @brief A point in time on this waiter's clock, such as a deadline.
   *
   * Only use a time point with the waiter that it came from. Each waiter can
   * have a different clock.
   */
  using time_point = std::chrono::time_point<waiter, time_duration>;

  /**
   * @brief Get the current time.
   *
   * Add a duration to it to get a deadline for `wait_until()`:
   *
   * ```cpp
   * auto const deadline = waiter.now() + 10ms;
   * ```
   *
   * @return time_point - the current time. It never goes backwards.
   */
  [[nodiscard]] time_point now()
  {
    return driver_now();
  }

  /**
   * @brief End the wait of the context that this waiter belongs to.
   *
   * If the context isn't waiting, the notification is kept, and its next call
   * to `wait()`, `wait_for()` or `wait_until()` returns immediately.
   *
   * This can be called from an interrupt or another thread, and from another
   * core if the implementation supports it.
   */
  void notify() noexcept
  {
    driver_notify();
  }

  /**
   * @brief Wait for a notification, with no time limit.
   *
   * A notification doesn't prove that the operation has finished. For example,
   * it can come from an interrupt of an earlier operation. Check the hardware
   * after each wait, and wait again if it hasn't finished:
   *
   * ```cpp
   * while (not is_finished()) {
   *   waiter.wait();
   * }
   * ```
   */
  void wait()
  {
    driver_wait();
  }

  /**
   * @brief Wait for a notification, but not longer than a certain time.
   *
   * For example, this updates a display when new data arrives, and at least
   * every 100 ms:
   *
   * ```cpp
   * hal::notifier data_ready;
   *
   * // Called by the interrupt when data arrives
   * void on_data()
   * {
   *   data_ready.notify();
   * }
   *
   * void run_display()
   * {
   *   // Passes the notifications to the context that runs this function
   *   hal::notifier::scope updates(data_ready,
   *                                []() noexcept { disable_interrupt(); });
   *   enable_interrupt();
   *
   *   while (true) {
   *     std::ignore = updates.wait_for(100ms);
   *     update_display();
   *   }
   * }
   * ```
   *
   * Each call can wait for the full time again. If an operation has to finish
   * within a certain time, pass a condition or use `wait_until()` instead.
   * Otherwise, every notification gives the operation more time.
   *
   * A notification doesn't prove that an operation has finished, so check the
   * hardware after each wait.
   *
   * @param p_timeout - the longest time to wait. If it's zero or negative, this
   * returns immediately. See "Timing granularity" in the class description.
   * @return true - a notification arrived, during this call or before it
   * @return false - the time is up, and no notification arrived
   */
  [[nodiscard]] bool wait_for(time_duration p_timeout)
  {
    return wait_until(deadline_after(p_timeout));
  }

  /**
   * @brief Wait until a condition is true, but not longer than a certain time.
   *
   * ```cpp
   * if (not waiter.wait_for(10ms, [this]() { return is_finished(); })) {
   *   throw hal::timed_out(this);
   * }
   * ```
   *
   * This checks the condition at the start, after each notification, and when
   * the time is up. Whatever makes the condition true must also call
   * `notify()`. Otherwise, this waits for the full time.
   *
   * The time limit covers the whole wait, however many notifications arrive.
   *
   * @param p_timeout - the longest time to wait. If it's zero or negative, this
   * only checks the condition. See "Timing granularity" in the class
   * description.
   * @param p_is_done - returns true once the wait is over. It's called by the
   * context that waits, never from an interrupt.
   * @return true - the condition is true
   * @return false - the time is up, and the condition is still false
   */
  [[nodiscard]] bool wait_for(time_duration p_timeout,
                              callable<bool()> auto&& p_is_done)
  {
    auto const deadline = deadline_after(p_timeout);
    while (not p_is_done()) {
      if (not wait_until(deadline)) {
        return p_is_done();
      }
    }
    return true;
  }

  /**
   * @brief Wait for a notification, but not longer than until a deadline.
   *
   * Use this if several steps have to finish by the same deadline. Everything
   * after the call to `now()` counts, including other work and other waits:
   *
   * ```cpp
   * start_transfer();
   * auto const deadline = waiter.now() + 10ms;
   * prepare_next_block();
   *
   * while (not is_finished()) {
   *   if (not waiter.wait_until(deadline)) {
   *     throw hal::timed_out(this);
   *   }
   * }
   * ```
   *
   * If a notification arrived before this call, this returns true, even if the
   * deadline has passed. An operation that finished isn't reported as a timeout
   * because the program was busy.
   *
   * A notification doesn't prove that an operation has finished, so check the
   * hardware after each wait.
   *
   * @param p_deadline - when to stop waiting. See "Timing granularity" in the
   * class description.
   * @return true - a notification arrived, during this call or before it
   * @return false - the deadline has passed, and no notification arrived
   */
  [[nodiscard]] bool wait_until(time_point p_deadline)
  {
    return driver_wait_until(p_deadline);
  }

  /**
   * @brief Pause the calling context for an amount of time.
   *
   * A notification doesn't end the sleep. It's kept for the next wait.
   *
   * @param p_duration - how long to sleep. If it's zero or negative, this
   * returns immediately. See "Timing granularity" in the class description.
   */
  void sleep_for(time_duration p_duration)
  {
    driver_sleep_for(p_duration);
  }

  /**
   * @brief Discard the notification that was kept, if there is one.
   *
   * `hal::notifier::scope` calls this when an operation ends, so that a late
   * notification can't end a wait of the next operation.
   */
  void clear() noexcept
  {
    driver_clear();
  }

protected:
  ~waiter() = default;

private:
  /**
   * @brief Implements `notify()`.
   *
   * End the wait, or keep one notification if the context isn't waiting.
   * Interrupts call this at any time, including between the check for a
   * notification and the start of a wait. The wait must still end.
   */
  virtual void driver_notify() noexcept = 0;

  /**
   * @brief Implements `wait()`.
   *
   * Return once there is a notification, and discard it. If one was kept,
   * return immediately.
   */
  virtual void driver_wait() = 0;

  /**
   * @brief Implements `now()`.
   *
   * @return time_point - the time since a start that the waiter chooses. Never
   * negative, and never earlier than what a previous call returned.
   */
  virtual time_point driver_now() = 0;

  /**
   * @brief Implements `wait_until()`.
   *
   * 1. If a notification was kept, discard it and return true, even if the
   *    deadline has passed.
   * 2. If the deadline has passed, return false. Keep a notification that
   *    arrives after step 1. Otherwise, a loop that calls this could continue
   *    forever if notifications arrive often enough.
   * 3. Wait for a notification or the deadline.
   *
   * `now()` can be up to one step of its clock behind the real time, so wait
   * for one step longer than the time that's left. Otherwise, the wait could
   * end early. A deadline before the start of the clock has always passed.
   *
   * @param p_deadline - when to stop waiting
   * @return true - a notification arrived, during this call or before it
   * @return false - the deadline has passed, and no notification arrived
   */
  virtual bool driver_wait_until(time_point p_deadline) = 0;

  /**
   * @brief Implements `sleep_for()`.
   *
   * Notifications don't end the sleep. Keep one that arrives for the next wait.
   *
   * @param p_duration - how long to sleep, rounded up to what the waiter can
   * measure. Return immediately if it's zero or negative.
   */
  virtual void driver_sleep_for(time_duration p_duration) = 0;

  /// Implements `clear()`. Do nothing if no notification was kept.
  virtual void driver_clear() noexcept = 0;

  /// The deadline for a timeout that starts now. A timeout too long to fit
  /// gives the last deadline there is. One that isn't positive gives the first,
  /// which has always passed.
  time_point deadline_after(time_duration p_timeout)
  {
    if (p_timeout <= time_duration::zero()) {
      return time_point::min();
    }
    auto const start = now();
    return start + std::min(p_timeout, time_point::max() - start);
  }
};

/**
 * @brief Returns the calling context's waiter.
 *
 * Installed by platforms and runtimes. A bare-metal platform typically returns
 * a single static waiter. An RTOS or fiber provider returns the waiter that
 * belongs to the currently running task or fiber.
 */
export using waiter_provider = waiter & (*)();

/// The installed waiter provider. nullptr until a platform installs one.
waiter_provider active_waiter_provider = nullptr;

/**
 * @brief Install a waiter provider.
 *
 * This is a plain store, not a synchronized one. Only call this before any
 * concurrency starts (scheduler, fibers, threads).
 *
 * @param p_provider - the provider to install
 * @return waiter_provider - the previously installed provider, or nullptr if
 * none was installed.
 */
export waiter_provider set_waiter_provider(waiter_provider p_provider) noexcept
{
  auto const previous = active_waiter_provider;
  active_waiter_provider = p_provider;
  return previous;
}

/**
 * @brief Get the installed waiter provider.
 *
 * @return waiter_provider - the installed provider, or nullptr if none has
 * been installed.
 */
export [[nodiscard]] waiter_provider get_waiter_provider() noexcept
{
  return active_waiter_provider;
}

/**
 * @brief The calling context's waiter, through the installed provider.
 *
 * With no provider installed, this terminates.
 *
 * @return waiter& - the waiter of the calling context
 */
export [[nodiscard]] waiter& current_waiter()
{
  if (active_waiter_provider == nullptr) [[unlikely]] {
    std::terminate();
  }
  return active_waiter_provider();
}

/**
 * @brief Yielding sleep for the calling context.
 *
 * Forwards to `current_waiter().sleep_for(p_duration)`. Use this for
 * millisecond-scale waits, such as waiting for a sensor conversion to finish.
 *
 * @param p_duration - the amount of time to sleep for
 */
export void sleep_for(time_duration p_duration)
{
  current_waiter().sleep_for(p_duration);
}

/**
 * @brief Spin the CPU on a steady clock without yielding to any other context.
 *
 * Only for microsecond-scale timing, such as bit-banging a protocol or a tight
 * polling loop. While this runs, no other context makes progress. Prefer
 * `hal::sleep_for` for anything longer.
 *
 * The wait is rounded up to the next tick of the clock, so it is never shorter
 * than requested.
 *
 * @param p_clock - the clock to measure the wait against
 * @param p_duration - the amount of time to spin for. Zero and negative
 * durations return immediately.
 */
export void busy_wait_without_yielding_for(steady_clock& p_clock,
                                           time_duration p_duration)
{
  if (p_duration <= time_duration::zero()) {
    return;
  }

  constexpr u64 nanoseconds_per_second = 1'000'000'000;
  auto const frequency = static_cast<u64>(
    p_clock.frequency().numerical_value_in(mp_units::si::hertz));
  auto const nanoseconds = static_cast<u64>(p_duration.count());
  auto const whole_seconds = nanoseconds / nanoseconds_per_second;
  auto const remainder = nanoseconds % nanoseconds_per_second;

  // Splitting off whole seconds keeps `remainder * frequency` below 2^63 for
  // any 32-bit frequency, so the tick calculation cannot overflow.
  auto const ticks = (whole_seconds * frequency) +
                     (((remainder * frequency) + nanoseconds_per_second - 1) /
                      nanoseconds_per_second);

  auto const start = p_clock.uptime();
  while ((p_clock.uptime() - start) < ticks) {
    continue;
  }
}

/**
 * @brief A single-pointer slot that passes a completion event to the context
 * waiting on it.
 *
 * When an operation starts, the waiting context's waiter is placed in the
 * slot. Whatever completes the operation, usually an ISR, calls `notify()`,
 * which wakes that waiter. While no operation is in progress, the slot is
 * empty and `notify()` does nothing.
 *
 * Each peripheral driver owns one notifier per operation it can wait on.
 *
 * Usage inside a driver:
 *
 * @code
 * void my_uart::driver_write(mem::scatter_span<hal::byte const> p_data)
 * {
 *   hal::notifier::scope operation(m_notifier, [this]() noexcept {
 *     disable_tx_dma_interrupt();
 *   });
 *   start_tx_dma(p_data);
 *   auto const deadline = operation.now() + 10ms;
 *   while (not tx_dma_finished()) {
 *     if (not operation.wait_until(deadline)) {
 *       throw hal::timed_out(this);
 *     }
 *   }
 * }
 *
 * void my_uart::tx_dma_isr()
 * {
 *   clear_tx_dma_flags();
 *   m_notifier.notify();
 * }
 * @endcode
 *
 * # Concurrency
 *
 * An operation can be completed by an interrupt, by another thread, or by
 * another core, as far as the waiter supports it.
 *
 * The slot is a volatile pointer, not an atomic one, so no atomic support is
 * required from the target. `notify()` observes either the old or the new
 * pointer. Because waiters have static lifetime and drivers re-check their
 * hardware after every wakeup, both outcomes are safe: the worst case is one
 * extra trip around the driver's wait loop.
 *
 * A driver must record that the operation is done before it calls `notify()`,
 * and must check that record after it makes the scope and before it waits, as
 * the example above does. The notifier then makes sure that a completion from
 * another core isn't missed: either `notify()` finds the waiter, or the driver
 * sees that the operation is done.
 *
 * # Sharing
 *
 * A notifier serves one operation at a time. A driver shared between contexts
 * must serialize its operations, for example with a mutex. Starting a second
 * operation while one is in progress is a contract violation.
 */
export class notifier
{
public:
  /**
   * @brief A disarm action that does nothing.
   *
   * Only for hardware that is known to stop notifying on its own once the
   * operation ends, for example a peripheral that disables its interrupt when
   * the transfer completes. If the hardware can still fire after the operation
   * ends, write a real disarm action instead. A notification that lands after
   * the scope ends is harmless to the waiter, but leaving the interrupt armed
   * wastes CPU time and can mask bugs.
   *
   * Passing this is always explicit, so a reader of the driver can see that
   * disarming was considered and deliberately skipped:
   *
   * @code
   * hal::notifier::scope operation(m_notifier, hal::notifier::no_disarm{});
   * @endcode
   */
  struct no_disarm
  {
    /// Does nothing.
    void operator()() const noexcept
    {
    }
  };

  /**
   * @brief RAII capture of the calling context's waiter for one operation.
   *
   * On construction, stores `current_waiter()` into the notifier. On
   * destruction, runs the disarm action, detaches the waiter from the
   * notifier, then discards a notification that was kept. Taking the disarm
   * action here, rather than relying on the driver's own guard objects,
   * guarantees that the hardware is disarmed first, regardless of the order
   * that local variables are declared in.
   *
   * @tparam Disarm - a callable invoked with no arguments that stops the
   * hardware from notifying for this operation, typically by disabling an
   * interrupt. It must be noexcept because it runs in a destructor, including
   * during stack unwinding. A disarm action is required. Pass
   * `hal::notifier::no_disarm{}` only when the hardware is known to stop
   * notifying on its own once the operation ends.
   */
  template<class Disarm>
  class scope
  {
  public:
    static_assert(std::is_nothrow_invocable_v<Disarm&>,
                  "The disarm action of a notifier::scope must be invocable "
                  "with no arguments and must be noexcept.");

    /**
     * @brief Capture the calling context's waiter into the notifier.
     *
     * Construct this before arming the hardware, so a completion that fires
     * immediately still reaches the waiter.
     *
     * The notifier must not already be in use by another operation. Violating
     * this is a contract violation.
     *
     * @param p_notifier - the driver's notifier
     * @param p_disarm - the action that disarms the hardware for this
     * operation
     */
    scope(notifier& p_notifier, Disarm p_disarm)
      : m_notifier(&p_notifier)
      , m_disarm(std::move(p_disarm))
    {
#if defined(__cpp_contracts)
      contract_assert(p_notifier.m_waiter == nullptr);
#else
      if (p_notifier.m_waiter != nullptr) [[unlikely]] {
        std::terminate();
      }
#endif
      m_notifier->m_waiter = &current_waiter();
      // Pairs with the fence in notify(). Another core sees the waiter before
      // this one checks whether the operation is done.
      std::atomic_thread_fence(std::memory_order_seq_cst);
    }

    scope(scope const&) = delete;
    scope& operator=(scope const&) = delete;
    scope(scope&&) = delete;
    scope& operator=(scope&&) = delete;

    /**
     * @brief Disarm the hardware, detach the waiter, and discard a
     * notification that was kept.
     *
     * The waiter is detached first, so an interrupt that lands between the two
     * can't leave a notification behind.
     */
    ~scope()
    {
      m_disarm();
      waiter* const waiting = m_notifier->m_waiter;
      m_notifier->m_waiter = nullptr;
      waiting->clear();
    }

    /**
     * @brief Wait for a notification, with no time limit.
     *
     * See `waiter::wait()`. Check the hardware after this returns.
     */
    void wait()
    {
      m_notifier->m_waiter->wait();
    }

    /**
     * @brief Wait for a notification, but not longer than a certain time.
     *
     * See `waiter::wait_for()`. Check the hardware after this returns.
     *
     * @param p_timeout - the longest time to wait
     * @return true - a notification arrived, during this call or before it
     * @return false - the time is up, and no notification arrived
     */
    [[nodiscard]] bool wait_for(time_duration p_timeout)
    {
      return m_notifier->m_waiter->wait_for(p_timeout);
    }

    /**
     * @brief Wait until a condition is true, but not longer than a certain
     * time.
     *
     * See `waiter::wait_for()`. The condition is only checked again after a
     * notification, so whatever makes it true must also call `notify()`.
     *
     * @param p_timeout - the longest time to wait
     * @param p_is_done - returns true once the wait is over
     * @return true - the condition is true
     * @return false - the time is up, and the condition is still false
     */
    [[nodiscard]] bool wait_for(time_duration p_timeout,
                                callable<bool()> auto&& p_is_done)
    {
      return m_notifier->m_waiter->wait_for(p_timeout, p_is_done);
    }

    /**
     * @brief Get the current time on the waiter's clock.
     *
     * See `waiter::now()`.
     *
     * @return waiter::time_point - the current time
     */
    [[nodiscard]] waiter::time_point now()
    {
      return m_notifier->m_waiter->now();
    }

    /**
     * @brief Wait for a notification, but not longer than until a deadline.
     *
     * See `waiter::wait_until()`. Check the hardware after this returns.
     *
     * @param p_deadline - when to stop waiting, for example `now() + 10ms`
     * @return true - a notification arrived, during this call or before it
     * @return false - the deadline has passed, and no notification arrived
     */
    [[nodiscard]] bool wait_until(waiter::time_point p_deadline)
    {
      return m_notifier->m_waiter->wait_until(p_deadline);
    }

  private:
    notifier* m_notifier;
    Disarm m_disarm;
  };

  /// Construct an idle notifier. `notify()` does nothing until an operation
  /// begins.
  notifier() noexcept = default;

  notifier(notifier const&) = delete;
  notifier& operator=(notifier const&) = delete;
  notifier(notifier&&) = delete;
  notifier& operator=(notifier&&) = delete;
  ~notifier() = default;

  /**
   * @brief Notify the waiter of the operation in progress, if any.
   *
   * Callable from any context, including ISRs. Does nothing if no operation is
   * in progress.
   */
  void notify() noexcept
  {
    // Pairs with the fence in scope's constructor. Another core sees what the
    // caller wrote before this, such as that the operation is done, before
    // this looks for a waiter. Without both fences, each side could miss the
    // other, and the waiter would never wake.
    std::atomic_thread_fence(std::memory_order_seq_cst);

    // Load the slot once into a local. Because the slot is volatile, the
    // compiler must emit exactly one load here, so it cannot load the slot
    // again between the null check and the call. The C++ standard does not
    // make this load safe against a concurrent write from an interrupt. It is
    // safe in practice because an aligned, pointer-sized load is a single
    // instruction on every supported target, so this sees either the old
    // pointer or the new one, never a mix of the two.
    waiter* const target = m_waiter;
    if (target != nullptr) {
      target->notify();
    }
  }

private:
  waiter* volatile m_waiter = nullptr;
};
}  // namespace hal::inline v5
