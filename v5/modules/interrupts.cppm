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

export module hal:interrupts;

import std;

import :units;
import :lifetime;
import :subscription;

export namespace hal::inline v5 {

/// An enumeration representing a digital state transition
enum class edge_trigger : u8
{
  /// Trigger the interrupt when a pin transitions from HIGH voltage to
  /// LOW voltage.
  falling = 0,
  /// Trigger the interrupt when a pin transitions from LOW voltage to
  /// HIGH voltage.
  rising = 1,
  /// Trigger the interrupt when a pin transitions it state
  both = 2,
};

/**
 * @brief Callback that a `hal::edge_triggered_interrupt` calls on an edge
 *
 * When the pin's voltage changes in the configured direction, the CPU pauses
 * the running code and jumps to the driver's interrupt handler, which calls
 * `callback()`. The paused code continues after the interrupt handler returns.
 *
 * Rules for the callback:
 *
 * - Keep it short and never wait in it. The paused code can't continue until
 *   it returns.
 * - Avoid exceptions and code that can fail. `callback()` is `noexcept`, so an
 *   exception that leaves it terminates the application.
 */
struct edge_triggered_callback
{
  /**
   * @brief Called when the pin's voltage changes in the configured direction
   *
   * @param p_state - the current logical state of the pin
   */
  virtual void callback(bool p_state) noexcept = 0;

protected:
  ~edge_triggered_callback() = default;
};

/**
 * @brief Digital interrupt pin hardware abstraction
 *
 * Use this to automatically call a function when a pin's state has
 * transitioned.
 *
 * The transition states are:
 *
 *   - falling edge: the pin reads a transitions from HIGH to LOW
 *   - rising edge: the pin reads a transitions from LOW to HIGH
 *   - both: the pin reads any state change
 *
 * Usage:
 *
 * ```cpp
 * class press_counter final : public hal::edge_triggered_callback
 * {
 * public:
 *   std::atomic<int> presses = 0;
 *
 * private:
 *   void callback(bool) noexcept override
 *   {
 *     presses = presses + 1;
 *   }
 * };
 *
 * press_counter counter;
 * button.configure({ .trigger = hal::edge_trigger::falling });
 * // Call counter.callback() each time the pin goes from high to low
 * auto const subscription = button.on_trigger(counter);
 * ```
 *
 * An `edge_triggered_interrupt` holds one callback at a time. If it already has
 * one, then `on_trigger()` throws `hal::subscription_busy`. To replace a
 * callback, call `reset()` on its subscription, then call `on_trigger()` with
 * the new one.
 *
 * Never do these in an interrupt handler or a callback:
 *
 * - call `on_trigger()`
 * - assign, `reset()` or destroy a subscription
 */
class edge_triggered_interrupt
{
public:
  /// @brief Generic settings for interrupt pins
  struct settings
  {
    /**
     * @brief The trigger condition that will signal the system to run the
     * callback.
     *
     */
    edge_trigger trigger = edge_trigger::rising;

    /**
     * @brief Enables default equality comparison
     *
     */
    bool operator==(settings const&) const = default;
  };

  /**
   * @brief Configure the interrupt pin to match the settings supplied
   *
   * @param p_settings - settings to apply to interrupt pin
   * @throws hal::operation_not_supported - if the settings could not be
   * achieved.
   */
  void configure(settings const& p_settings)
  {
    driver_configure(p_settings);
  }

  /**
   * @brief Register a callback for the rest of the program
   *
   * Any state transitions before this is called are lost.
   *
   * The callback can't be removed or replaced.
   *
   * @pre Not called from an interrupt handler or a callback.
   *
   * @param p_callback - callback with static storage duration
   * @throws hal::subscription_busy - if a callback is already registered
   */
  void on_trigger(static_ref<edge_triggered_callback> p_callback)
  {
    driver_on_trigger(*p_callback);
  }

  /**
   * @brief Register a callback until the returned subscription is destroyed
   *
   * Any state transitions before this is called are lost.
   *
   * @pre Not called from an interrupt handler or a callback.
   *
   * @param p_callback - callback to invoke when the trigger condition occurs
   * @return subscription - removes the callback when destroyed. Don't destroy
   * it in an interrupt handler or a callback.
   * @throws hal::subscription_busy - if a callback is already registered
   */
  subscription on_trigger(edge_triggered_callback& p_callback
                          [[clang::lifetimebound]]) [[clang::lifetimebound]]
  {
    driver_on_trigger(p_callback);
    return subscription::make<&edge_triggered_interrupt::driver_clear_trigger>(
      *this);
  }

protected:
  ~edge_triggered_interrupt() = default;

private:
  virtual void driver_configure(settings const& p_settings) = 0;
  /// Store the callback. Throw hal::subscription_busy if one is already
  /// registered.
  virtual void driver_on_trigger(edge_triggered_callback& p_callback) = 0;
  /// Remove the callback. The interrupt can happen at any time, so remove it
  /// with a single word store or while the interrupt is disabled.
  virtual void driver_clear_trigger() noexcept = 0;
};

/**
 * @brief Callback that a `hal::timed_interrupt` calls when its time is up
 *
 * When the timer expires, the CPU pauses the running code and jumps to the
 * driver's interrupt handler, which calls `callback()`. The paused code
 * continues after the interrupt handler returns.
 *
 * Rules for the callback:
 *
 * - Keep it short and never wait in it. The paused code can't continue until
 *   it returns.
 * - Avoid exceptions and code that can fail. `callback()` is `noexcept`, so an
 *   exception that leaves it terminates the application.
 *
 * The callback can call `timed_interrupt::schedule()` to start the timer again
 * and `timed_interrupt::cancel()` to stop it.
 */
struct timed_callback
{
  /**
   * @brief Called each time the timer expires
   */
  virtual void callback() noexcept = 0;

protected:
  ~timed_callback() = default;
};

/**
 * @brief Determines whether an armed timer fires once or repeatedly
 */
enum class timer_mode : u8
{
  /// The timer expires a single time after the delay elapses, then stops.
  one_shot,
  /// The timer expires after the delay elapses, then automatically re-arms
  /// with the same delay, repeating until cancel() is called or the
  /// subscription is destroyed.
  periodic
};

/**
 * @brief An abstraction for hardware timed interrupts
 *
 * Use this interface for devices and peripherals that have timer like
 * capabilities, such that, when a timer's time has expired, an event,
 * interrupt, or signal is generated.
 *
 * Registering a callback and arming the timer are separate. on_expire()
 * registers the one callback the timer calls. schedule() and cancel() arm and
 * stop the timer as often as needed without touching the registration, so a
 * one-shot timer is re-armed simply by calling schedule() again.
 *
 * Timer drivers tick period must be an integer multiple of 1 nanosecond,
 * meaning that the only tick period allowed are 1ns, 2ns, up to the maximum
 * holdable in a std::chrono::nanosecond type. sub-nanosecond tick periods are
 * not allowed.
 *
 * Usage:
 *
 * ```cpp
 * class ticker final : public hal::timed_callback
 * {
 * public:
 *   std::atomic<int> ticks = 0;
 *
 * private:
 *   void callback() noexcept override
 *   {
 *     ticks = ticks + 1;
 *   }
 * };
 *
 * ticker counter;
 * auto const subscription = timer.on_expire(counter);
 * // Call counter.callback() every 10 ms
 * timer.schedule(10ms, hal::timer_mode::periodic);
 * ```
 *
 * A `timed_interrupt` holds one callback at a time. If it already has one, then
 * `on_expire()` throws `hal::subscription_busy`. To replace a callback, call
 * `reset()` on its subscription, then call `on_expire()` with the new one.
 *
 * Never do these in an interrupt handler or a callback:
 *
 * - call `on_expire()`
 * - assign, `reset()` or destroy a subscription
 *
 * `schedule()`, `cancel()` and `scheduled()` can be called in both.
 */
class timed_interrupt
{
public:
  /**
   * @brief Determine if the timer is currently armed
   *
   * This can be called from an interrupt handler or a callback.
   *
   * @return true - if the timer is armed and has not expired yet, or is armed
   * in periodic mode. false otherwise.
   */
  [[nodiscard]] bool scheduled()
  {
    return driver_scheduled();
  }

  /**
   * @brief Arm the timer to expire after a delay
   *
   * If the timer is already armed, it is restarted with the new delay and
   * mode. The timer is armed even if no callback is registered; in that case
   * nothing is called when it expires.
   *
   * The delay is rounded up to a whole number of tick periods, and is at
   * least one, so the timer never expires sooner than requested. For example,
   * if the tick period is 1ms, a delay of 500us expires after 1ms, and a delay
   * of 2.5ms after 3ms. Waiters that time out with this timer rely on it: a
   * timeout that ends early can fail an operation that would have finished.
   *
   * This can be called from an interrupt handler or a callback. If the timer
   * can't achieve the delay, then this throws. An exception that leaves the
   * callback terminates the application, so only use delays that the timer
   * supports there.
   *
   * @param p_delay - the amount of time until the timer expires
   * @param p_mode - whether the timer expires once or repeatedly, see
   * `timer_mode`
   * @throws hal::argument_out_of_domain - if p_delay cannot be achieved
   */
  void schedule(time_duration p_delay, timer_mode p_mode = timer_mode::one_shot)
  {
    driver_schedule(p_delay, p_mode);
  }

  /**
   * @brief Stop the timer if it is armed
   *
   * Does nothing if the timer is not armed. The registered callback stays
   * registered. This can be called from an interrupt handler or a callback.
   */
  void cancel() noexcept
  {
    driver_cancel();
  }

  /**
   * @brief Register a callback for the rest of the program
   *
   * The callback can't be removed or replaced. `schedule()` and `cancel()`
   * still start and stop the timer.
   *
   * @pre Not called from an interrupt handler or a callback.
   *
   * @param p_callback - callback with static storage duration
   * @throws hal::subscription_busy - if a callback is already registered
   */
  void on_expire(static_ref<timed_callback> p_callback)
  {
    driver_on_expire(*p_callback);
  }

  /**
   * @brief Register a callback until the returned subscription is destroyed
   *
   * Destroying the subscription also cancels the timer if it is armed.
   *
   * @pre Not called from an interrupt handler or a callback.
   *
   * @param p_callback - callback to invoke each time the timer expires
   * @return subscription - cancels the timer and removes the callback when
   * destroyed. Don't destroy it in an interrupt handler or a callback.
   * @throws hal::subscription_busy - if a callback is already registered
   */
  subscription on_expire(timed_callback& p_callback [[clang::lifetimebound]])
    [[clang::lifetimebound]]
  {
    driver_on_expire(p_callback);
    return subscription::make<&timed_interrupt::driver_clear_expire>(*this);
  }

protected:
  ~timed_interrupt() = default;

private:
  virtual bool driver_scheduled() = 0;
  /// Arm or restart the timer. Must work when called from an interrupt handler.
  virtual void driver_schedule(time_duration p_delay, timer_mode p_mode) = 0;
  /// Stop the timer. Must work when called from an interrupt handler.
  virtual void driver_cancel() noexcept = 0;
  /// Store the callback. Throw hal::subscription_busy if one is already
  /// registered.
  virtual void driver_on_expire(timed_callback& p_callback) = 0;
  /// Stop the timer and remove the callback. The interrupt can happen at any
  /// time, so remove the callback with a single word store or while the
  /// interrupt is disabled.
  virtual void driver_clear_expire() noexcept = 0;
};
}  // namespace hal::inline v5
