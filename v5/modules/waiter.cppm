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
 * @brief How a context of execution waits: for a notification, or for time to
 * pass.
 *
 * The name means the one who waits, not the one who serves. To wait with a time
 * limit, ask the waiter for the time, add how long to wait, and wait until
 * then:
 *
 * ```cpp
 * auto const deadline = waiter.now() + 10ms;
 * bool const notified = waiter.wait_until(deadline);
 * ```
 *
 * Applications rarely use a waiter directly: `hal::sleep_for()` is enough for
 * most of them. Drivers that wait on hardware never hold one either. They hold
 * a `hal::notifier`, which points at the waiter of whichever context is waiting
 * on the driver's operation. Whatever completes the operation (an ISR, an RTOS
 * deferred-interrupt task, a host thread) calls `notify()` through that
 * notifier, which offers nothing that could block.
 *
 * Implemented by waiter providers: a WFI/sleep based provider on bare metal,
 * an RTOS provider, a fiber provider, or a std-based provider on hosts. Each
 * context of execution (the main loop, a task, a fiber, a thread) owns exactly
 * one waiter, returned by `hal::current_waiter()` while that context
 * is running.
 *
 * # Lifetime
 *
 * A waiter must have static lifetime, or live for as long as the application
 * that uses it. An interrupt that captured a pointer to a waiter may notify it
 * after the operation that armed it has ended, so a waiter must never be
 * destroyed while any notifier could still reach it.
 *
 * # Timing granularity
 *
 * The resolution of every duration passed to this interface is defined by the
 * provider. A provider that can only wait in whole milliseconds waits in whole
 * milliseconds. That is the granularity the system provides.
 *
 * A provider rounds a duration up to its granularity, never down, so a
 * timeout never ends early and a sleep is never shorter than requested. A
 * provider that waits in whole milliseconds waits 3 ms when given 2.5 ms.
 * Drivers rely on this: a timeout that ends early can fail an operation that
 * would have finished.
 *
 * # Interrupt context
 *
 * None of the blocking APIs may be called from an interrupt service routine.
 * Doing so is a contract violation. Providers are encouraged to detect this
 * and terminate.
 */
export class waiter
{
public:
  /**
   * @brief A point in time on this waiter's clock, for example a deadline.
   *
   * It counts from a start that each waiter chooses, so only use a time point
   * with the waiter that made it, or with one that reads the same clock. The
   * type can't tell waiters apart.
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
   * The time never goes backwards. It moves in steps of the provider's
   * granularity, and `wait_until()` allows for that, so a deadline made this
   * way never ends a wait early.
   *
   * @return time_point - the current time
   */
  [[nodiscard]] time_point now()
  {
    return driver_now();
  }

  /**
   * @brief Wake the context that waits on this waiter.
   *
   * If no context is waiting yet, the notification latches and the next call to
   * `wait()`, `wait_for()` or `wait_until()` returns immediately.
   *
   * Callable from any context: ISR, task, thread, or another core, as far as
   * the provider implementing this waiter supports it.
   */
  void notify() noexcept
  {
    driver_notify();
  }

  /**
   * @brief Block until notified, or return at once if a notify is latched.
   *
   * Returning from this function does not prove that the operation being
   * waited on has completed. A latched notification can be stale, left behind
   * by an interrupt that fired after an earlier operation ended. Callers must
   * re-check the completion state of their hardware after this returns and
   * wait again if the operation is not done.
   */
  void wait()
  {
    driver_wait();
  }

  /**
   * @brief Block until notified or until the timeout has elapsed.
   *
   * Same semantics as `wait()`, including the requirement to re-check
   * hardware state after returning, but gives up after `p_timeout`.
   *
   * Each call starts the time over. To wait in a loop, use `now()` and
   * `wait_until()`, or pass the condition to `wait_for()`.
   *
   * @param p_timeout - how long to wait for a notification before giving up.
   * The wait is never shorter, but may be longer: see "Timing granularity" in
   * the class description.
   * @return true - a notification was received (or was already latched)
   * @return false - the timeout elapsed without a notification
   */
  [[nodiscard]] bool wait_for(time_duration p_timeout)
  {
    return wait_until(deadline_after(p_timeout));
  }

  /**
   * @brief Block until a condition is true or until the timeout has elapsed.
   *
   * Checks the condition right away, then again after each notification. The
   * timeout covers the whole wait, however many notifications arrive. To do
   * other work that counts toward the timeout before waiting, use `now()` and
   * `wait_until()`.
   *
   * The condition is called by the waiting context, never from an interrupt.
   *
   * Usage:
   *
   * ```cpp
   * if (not waiter.wait_for(10ms, [this]() { return is_finished(); })) {
   *   throw hal::timed_out(this);
   * }
   * ```
   *
   * @param p_timeout - how long to wait for the condition before giving up.
   * The wait is never shorter, but may be longer: see "Timing granularity" in
   * the class description.
   * @param p_is_done - returns true once the wait is over
   * @return true - the condition is true
   * @return false - the timeout elapsed and the condition is still false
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
   * @brief Block until notified or until a deadline passes.
   *
   * Same semantics as `wait()`, including the requirement to re-check
   * hardware state after returning, but gives up at `p_deadline`.
   *
   * Make the deadline once and pass it to every call. Work done before a call
   * counts toward it, and so does waiting for something else, for example with
   * `sleep_for()` or by using another driver. Notifications don't move it,
   * however many arrive. Calling `wait_for()` in a loop starts the time over
   * on each call instead, so if notifications keep coming without finishing
   * the operation, that loop never ends.
   *
   * Usage:
   *
   * ```cpp
   * auto const deadline = waiter.now() + 10ms;
   * prepare_next_block();
   * while (not is_finished()) {
   *   if (not waiter.wait_until(deadline)) {
   *     throw hal::timed_out(this);
   *   }
   * }
   * ```
   *
   * If a notification is already latched, this returns true even after the
   * deadline, so that an operation that finished in time isn't reported as a
   * timeout because its context was busy.
   *
   * @param p_deadline - when to give up, on this waiter's clock. The wait never
   * ends sooner, but may end later: see "Timing granularity" in the class
   * description.
   * @return true - a notification was received (or was already latched)
   * @return false - the deadline passed without a notification
   */
  [[nodiscard]] bool wait_until(time_point p_deadline)
  {
    return driver_wait_until(p_deadline);
  }

  /**
   * @brief Suspend the calling context for a duration.
   *
   * Notifications do not wake the context early. Under a provider with other
   * contexts to run, the time is yielded to them.
   *
   * @param p_duration - the amount of time to sleep for. The sleep is never
   * shorter, but may be longer: see "Timing granularity" in the class
   * description.
   */
  void sleep_for(time_duration p_duration)
  {
    driver_sleep_for(p_duration);
  }

  /**
   * @brief Discard any latched notification.
   *
   * Called by `hal::notifier::scope` when an operation ends, so a notification
   * that lands after a timeout cannot wake the next operation early.
   */
  void clear() noexcept
  {
    driver_clear();
  }

protected:
  ~waiter() = default;

private:
  virtual void driver_notify() noexcept = 0;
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
   * If a notification is latched, discard it and return true, even if the
   * deadline already passed. Check for that first. If the deadline has passed
   * by then, return false and leave any later notification latched, so that
   * frequent notifications can't keep a loop that calls this going forever.
   *
   * A deadline may have been made part-way through a step of the clock that
   * `now()` reads. Wait one step longer to make up for that, so the wait never
   * ends early. A deadline before the clock's start has always passed.
   *
   * @param p_deadline - when to give up
   * @return true - a notification was received (or was already latched)
   * @return false - the deadline passed without a notification
   */
  virtual bool driver_wait_until(time_point p_deadline) = 0;

  virtual void driver_sleep_for(time_duration p_duration) = 0;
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
 * another core, as far as the waiter's provider supports it.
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
   * notifier, then clears any latched notification. Taking the disarm action
   * here, rather than relying on the driver's own guard objects, guarantees the
   * hardware is disarmed before the latch is cleared, regardless of the order
   * local variables are declared in.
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
      , m_waiter(&current_waiter())
      , m_disarm(std::move(p_disarm))
    {
#if defined(__cpp_contracts)
      contract_assert(p_notifier.m_waiter == nullptr);
#else
      if (p_notifier.m_waiter != nullptr) [[unlikely]] {
        std::terminate();
      }
#endif
      m_notifier->m_waiter = m_waiter;
      // Pairs with the fence in notify(). Another core sees the waiter before
      // this one checks whether the operation is done.
      std::atomic_thread_fence(std::memory_order_seq_cst);
    }

    scope(scope const&) = delete;
    scope& operator=(scope const&) = delete;
    scope(scope&&) = delete;
    scope& operator=(scope&&) = delete;

    /**
     * @brief Disarm the hardware, detach the waiter, and clear the latch.
     *
     * The waiter is detached before the latch is cleared, so an interrupt
     * landing between the two cannot leave a stale notification behind.
     */
    ~scope()
    {
      m_disarm();
      m_notifier->m_waiter = nullptr;
      m_waiter->clear();
    }

    /**
     * @brief Block until notified.
     *
     * See `waiter::wait()`. Re-check the hardware after this returns.
     */
    void wait()
    {
      m_waiter->wait();
    }

    /**
     * @brief Block until notified or until the timeout elapses.
     *
     * See `waiter::wait_for()`. Re-check the hardware after this returns.
     *
     * @param p_timeout - the maximum amount of time to wait for
     * @return true - a notification was received
     * @return false - the timeout elapsed without a notification
     */
    [[nodiscard]] bool wait_for(time_duration p_timeout)
    {
      return m_waiter->wait_for(p_timeout);
    }

    /**
     * @brief Block until a condition is true or until the timeout elapses.
     *
     * See `waiter::wait_for()`. The timeout covers the whole wait, and there's
     * no need to re-check the hardware after this returns.
     *
     * @param p_timeout - the maximum amount of time to wait for
     * @param p_is_done - returns true once the wait is over
     * @return true - the condition is true
     * @return false - the timeout elapsed and the condition is still false
     */
    [[nodiscard]] bool wait_for(time_duration p_timeout,
                                callable<bool()> auto&& p_is_done)
    {
      return m_waiter->wait_for(p_timeout, p_is_done);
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
      return m_waiter->now();
    }

    /**
     * @brief Block until notified or until a deadline passes.
     *
     * See `waiter::wait_until()`. Re-check the hardware after this returns.
     *
     * @param p_deadline - when to give up, for example `now() + 10ms`
     * @return true - a notification was received
     * @return false - the deadline passed without a notification
     */
    [[nodiscard]] bool wait_until(waiter::time_point p_deadline)
    {
      return m_waiter->wait_until(p_deadline);
    }

  private:
    notifier* m_notifier;
    waiter* m_waiter;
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
