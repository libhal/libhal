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

export module hal:can;

import std;

export import scatter_span;
import :units;
import :containers;
import :lifetime;
import :subscription;

namespace hal::inline v5 {
/**
 * @brief A standard CAN message
 *
 */
export struct can_message
{
  /**
   * @brief Memory containing a standard or extended CAN ID
   *
   * Bits 29 to 31 are reserved and should only be set to 0s.
   *
   */
  hal::u32 id = 0;

  /**
   * @brief Determines if this message ID is an extended ID or not
   *
   * When set to `true`, will treat all 29 bits of the ID of the message.
   * When set to `false`, then this is a standard can message and only the first
   * 11 bits will be used for the message ID.
   */
  bool extended = false;

  /**
   * @brief Determines if this message is a remote request
   *
   * In general, using remote request frames are bad practice and cause issues
   * on the CAN BUS.
   *
   */
  bool remote_request = false;

  /**
   * @brief The number of valid elements in the payload
   *
   * Can be between 0 and 8. A length value above 8 should be considered
   * invalid and can be discarded.
   */
  u8 length = 0;

  /**
   * @brief Reserved aligning byte allocated to 4 for potential further changes
   *
   * Never set this value to anything other than 0.
   */
  u8 reserved0 = 0;

  /**
   * @brief Message data contents
   *
   */
  std::array<hal::byte, 8> payload{};

  /**
   * @brief Compares a can message to itself to verify if they are the same
   *
   * NOTE: This comparison only checks the valid payload bytes in the payload
   * based on the length. If the length is 1 and the second byte in the payload
   * between messages do not match, then the can messages are still considered
   * equal.
   *
   * @param p_other - the other can_message to compare against
   * @return true - the two can messages are identical
   * @return false - the two can messages are not identical
   */
  constexpr bool operator==(can_message const& p_other) const
  {
    if (length != p_other.length) {
      return false;
    }
    if (id != p_other.id) {
      return false;
    }
    if (remote_request != p_other.remote_request) {
      return false;
    }
    if (extended != p_other.extended) {
      return false;
    }
    for (usize i = 0; i < length; i++) {
      if (payload[i] != p_other.payload[i]) {
        return false;
      }
    }

    return true;
  }
};

/// Storage occupied by a standard CAN message, in bytes.
constexpr auto can_message_size = sizeof(can_message);
static_assert(can_message_size == 16, "sizeof(hal::can_message) != 16 Bytes");

/**
 * @brief Controller Area Network (CAN bus) hardware abstraction interface with
 * message buffering.
 *
 * Implementations of this interface are sharable across multiple applications
 * and device drivers.
 *
 * Buffered can provides easy access to all can messages received by the CAN bus
 * allowing multiple device drivers to use the same buffered can for their
 * operations.
 *
 * This interface does not provide APIs for CAN message hardware filtering. The
 * hardware implementation for CAN message filter varies wildly across devices
 * and thus a common API is infeasible. So we rely on the concrete classes, the
 * implementations of this interface to provide APIs for setting the CAN filter
 * for the specific hardware. Hardware filtering is a best effort with the
 * resources available. It is often not possible to filter every possible ID in
 * hardware that your application is interested in. Thus, must expect that the
 * CAN message receive buffer.
 *
 * All implementations MUST allow the user to supply their own message buffer of
 * arbitrary size. This allows a developer the ability to tailored the buffer
 * size to the needs of the application.
 *
 * All CAN messages that pass through the hardware filter will be added to the,
 * message circular buffer.
 */
export class can_transceiver
{
public:
  /**
   * @return the device's operating baud rate in hertz
   */
  hertz baud_rate()
  {
    return driver_baud_rate();
  }

  /**
   * @brief Send a can message over the can network
   *
   * Returns once the driver has accepted the message, which can be before it is
   * transmitted. Returning doesn't mean that another device received it.
   *
   * If the driver has no space for the message, it waits a short time for an
   * earlier message to be transmitted.
   *
   * @param p_message - a message to be sent over the can network
   * @throws hal::operation_not_permitted - or a derivative of this class, if
   *         the can device has entered the "bus-off" state. This can happen if
   *         a critical fault in the bus has occurred. A call to `bus_on()`
   *         will need to be issued to attempt to talk on the bus again. See
   *         `bus_on()` for more details.
   * @throws hal::timed_out - if there is still no space after that time. The
   *         bus is then either stuck, such as when no other device acknowledges
   *         the messages, or too busy. This message isn't transmitted, and the
   *         earlier ones keep waiting. Each driver documents how long it waits.
   *         A driver that can't detect this, such as one for a USB adapter,
   *         never throws it.
   */
  void send(can_message const& p_message)
  {
    driver_send(p_message);
  }

  /**
   * @brief Returns this CAN driver's message receive buffer
   *
   * Use this with `receive_count()` to find out how many new messages have
   * arrived and where they are. See the docs for `receive_count()`.
   *
   * This API will work even if the CAN peripheral is "bus-off".
   *
   * @return circular_span<can_message const> - a const span to the
   * receive buffer used by the transceiver. Calling `size()` on the span will
   * always return a value of at least 1. Holds messages accepted by the can
   * message filter that were seen on the can bus.
   */
  circular_span<can_message const> receive_buffer()
  {
    return driver_receive_buffer();
  }

  /**
   * @brief Returns the total number of messages received
   *
   * The count starts at 0 when the driver is created and increases by one for
   * every message written into the receive buffer. It never goes back, except
   * that it wraps from the maximum value of `usize` to 0.
   *
   * Subtract an earlier count to find how many messages arrived since then.
   * The subtraction is unsigned, so it stays correct across the wrap:
   *
   * @code
   *
   * auto const before = can.receive_count();
   * // ... wait for new messages ...
   * auto const received = can.receive_count() - before;
   *
   * @endcode
   *
   * If `received` is larger than `receive_buffer().size()`, the oldest of
   * those messages were overwritten before they could be read.
   *
   * `receive_buffer()` returns a `circular_span`, which wraps any index to its
   * size, so a count can index it directly. The next message will be written at
   * `buffer[can.receive_count()]`, and the messages that arrived since `before`
   * are, oldest first:
   *
   * @code
   *
   * auto const buffer = can.receive_buffer();
   * for (hal::usize i = 0; i < received; i++) {
   *   auto const& message = buffer[before + i];
   * }
   *
   * @endcode
   *
   * When the count wraps to 0, indexes taken from it jump to 0 too, unless the
   * buffer's size is a power of two.
   *
   * The count does not change while the device is "bus-off".
   *
   * @return usize - the number of messages received since the driver was
   * created, modulo the range of `usize`
   */
  [[nodiscard]] usize receive_count()
  {
    return driver_receive_count();
  }

protected:
  ~can_transceiver() = default;

private:
  virtual hertz driver_baud_rate() = 0;
  virtual void driver_send(can_message const& p_message) = 0;
  virtual circular_span<can_message const> driver_receive_buffer() = 0;
  virtual usize driver_receive_count() = 0;
};

/**
 * @brief Selects which messages a `hal::can_receive_callback` receives
 *
 * ```cpp
 * // Every message
 * hal::can_receive_filter{};
 * // Only ID 0x120
 * hal::can_receive_filter{ .id = 0x120, .mask = 0x1FFF'FFFF };
 * // IDs 0x100 to 0x10F, and extended IDs ending in those bits
 * hal::can_receive_filter{ .id = 0x100, .mask = 0x7F0 };
 * ```
 *
 * A message passes the filter when `(message.id & mask) == (id & mask)`. Each
 * 1 bit in `mask` is an ID bit that must match. If `mask` is 0, then every
 * message passes.
 *
 * The filter doesn't check whether an ID is standard or extended. If the bits
 * selected by `mask` match, then both pass. To keep out extended IDs that end
 * in the same 11 bits as a standard ID, set bits 11 to 28 of `mask` too.
 *
 * The CAN controller's hardware filters come first. If they reject a message,
 * then it never reaches this filter.
 */
export struct can_receive_filter
{
  /// ID to compare against, after masking
  u32 id = 0;
  /// ID bits that must match; zero passes every message
  u32 mask = 0;

  /**
   * @param p_message - a received message
   * @return true - if the message passes this filter
   */
  [[nodiscard]] constexpr bool matches(
    can_message const& p_message) const noexcept
  {
    return (p_message.id & mask) == (id & mask);
  }

  /// Compare receive-filter identifiers and masks.
  constexpr bool operator==(can_receive_filter const&) const = default;
};

/**
 * @brief Callback that a `hal::can_interrupt` calls when a message is received
 *
 * When a message is received, the CPU pauses the running code and jumps to the
 * driver's interrupt handler. The interrupt handler calls `callback()` if the
 * message passes the callback's `hal::can_receive_filter`. The paused code
 * continues after the interrupt handler returns.
 *
 * Rules for the callback:
 *
 * - Keep it short and never wait in it. The paused code can't continue until
 *   it returns.
 * - Avoid exceptions and code that can fail. `callback()` is `noexcept`, so an
 *   exception that leaves it terminates the application.
 * - Use `std::atomic` or `std::atomic_thread_fence()` to share data with the
 *   rest of the program. On a computer or a chip with several cores, the
 *   callback can run at the same time as other code, and
 *   `std::atomic_signal_fence()` doesn't protect against that.
 */
export struct can_receive_callback
{
  /**
   * @brief Called when a message passes the filter
   *
   * @param p_message - the received message. The reference is only valid until
   * the callback returns. Copy the message to keep it.
   */
  virtual void callback(can_message const& p_message) noexcept = 0;

protected:
  ~can_receive_callback() = default;
};

/**
 * @brief Calls a callback each time a CAN message is received
 *
 * Usage:
 *
 * ```cpp
 * class motor_status final : public hal::can_receive_callback
 * {
 * public:
 *   std::atomic<hal::byte> temperature = 0;
 *
 * private:
 *   void callback(hal::can_message const& p_message) noexcept override
 *   {
 *     temperature = p_message.payload[0];
 *   }
 * };
 *
 * motor_status status;
 * // Call status.callback() for each message with the ID 0x120
 * auto const subscription =
 *   can_interrupt.on_receive(status, { .id = 0x120, .mask = 0x1FFF'FFFF });
 * ```
 *
 * A `can_interrupt` holds one callback at a time. If it already has one, then
 * `on_receive()` throws `hal::subscription_busy`. To replace a callback, call
 * `reset()` on its subscription, then call `on_receive()` with the new one.
 *
 * Never do these in an interrupt handler or a callback:
 *
 * - call `on_receive()`
 * - assign, `reset()` or destroy a subscription
 *
 * Some CAN drivers don't provide a `can_interrupt`, because their hardware
 * can't interrupt the CPU when a message is received. With those drivers, call
 * `can_transceiver::receive_count()` regularly. If the count has changed, then
 * there are new messages in `can_transceiver::receive_buffer()`.
 */
export class can_interrupt
{
public:
  /**
   * @brief Register a callback for the rest of the program
   *
   * The callback can't be removed or replaced.
   *
   * The callback isn't called for messages that were received before it was
   * registered. Those messages still go into the receive buffer of the
   * `can_transceiver`.
   *
   * @pre Not called from an interrupt handler or a callback.
   *
   * @param p_callback - callback with static storage duration
   * @param p_filter - the messages to receive; every message by default
   * @throws hal::subscription_busy - if a callback is already registered
   */
  void on_receive(static_ref<can_receive_callback> p_callback,
                  can_receive_filter p_filter = {})
  {
    driver_on_receive(*p_callback, p_filter);
  }

  /**
   * @brief Register a callback until the returned subscription is destroyed
   *
   * The callback isn't called for messages that were received before it was
   * registered. Those messages still go into the receive buffer of the
   * `can_transceiver`.
   *
   * @pre Not called from an interrupt handler or a callback.
   *
   * @param p_callback - the callback to call
   * @param p_filter - the messages to receive; every message by default
   * @return subscription - removes the callback when destroyed. Don't destroy
   * it in an interrupt handler or a callback.
   * @throws hal::subscription_busy - if a callback is already registered
   */
  [[nodiscard]] subscription on_receive(can_receive_callback& p_callback
                                        [[clang::lifetimebound]],
                                        can_receive_filter p_filter = {})
    [[clang::lifetimebound]]
  {
    driver_on_receive(p_callback, p_filter);
    return subscription::make<&can_interrupt::driver_clear_receive>(*this);
  }

protected:
  ~can_interrupt() = default;

private:
  /// Store the callback and its filter. Only call the callback for messages
  /// where `p_filter.matches(message)` is true. Throw hal::subscription_busy
  /// if a callback is already registered.
  virtual void driver_on_receive(can_receive_callback& p_callback,
                                 can_receive_filter p_filter) = 0;
  /// Remove the callback. The interrupt can happen at any time, so remove it
  /// with a single word store or while the interrupt is disabled.
  virtual void driver_clear_receive() noexcept = 0;
};

/**
 * @brief Message acceptance mode for the can bus
 *
 */
export enum class can_message_acceptance : u8
{
  /// Accept no messages over the bus
  none,
  /// Accept all messages, ignore all filters
  all,
  /// Only accept messages that pass through filters. If no filters have been
  /// setup, then no messages will be received.
  filtered,
};

/**
 * @brief Callback that a `hal::can_bus_manager` calls on bus-off
 *
 * When the CAN device goes bus-off, the CPU pauses the running code and jumps
 * to the driver's interrupt handler, which calls `callback()`. The paused code
 * continues after the interrupt handler returns.
 *
 * Rules for the callback:
 *
 * - Keep it short and never wait in it. The paused code can't continue until
 *   it returns.
 * - Avoid exceptions and code that can fail. `callback()` is `noexcept`, so an
 *   exception that leaves it terminates the application.
 * - Don't call `can_bus_manager::bus_on()` in it. Call it from the application
 *   instead.
 */
export struct can_bus_off_callback
{
  /// Called when the CAN device enters the bus-off state
  virtual void callback() noexcept = 0;

protected:
  ~can_bus_off_callback() = default;
};

/**
 * @brief CAN Bus configuration & control hardware abstraction interface
 *
 * Implementations of this interface are NOT sharable across multiple device or
 * applications drivers. Generally a single application or process should
 * control the CAN bus.
 *
 * Usage:
 *
 * ```cpp
 * class bus_off_flag final : public hal::can_bus_off_callback
 * {
 * public:
 *   std::atomic<bool> is_off = false;
 *
 * private:
 *   void callback() noexcept override
 *   {
 *     is_off = true;
 *   }
 * };
 *
 * bus_off_flag bus_off;
 * can_manager.baud_rate(1'000'000);
 * auto const subscription = can_manager.on_bus_off(bus_off);
 *
 * // In the application's loop
 * if (bus_off.is_off) {
 *   bus_off.is_off = false;
 *   can_manager.bus_on();
 * }
 * ```
 *
 * A `can_bus_manager` holds one callback at a time. If it already has one, then
 * `on_bus_off()` throws `hal::subscription_busy`. To replace a callback, call
 * `reset()` on its subscription, then call `on_bus_off()` with the new one.
 *
 * Never do these in an interrupt handler or a callback:
 *
 * - call `on_bus_off()`
 * - assign, `reset()` or destroy a subscription
 */
export class can_bus_manager
{
public:
  /**
   * @brief Set the can bus baud rate
   *
   * The baud rate is the communication rate of the can bus. At a baud rate of
   * 1MHz, each bit has a width of 1us. At 100kHz, each bit has a width of 10us.
   * The developer must ensure that the baud rate is set to the correct
   * communication rate for all devices on the bus. If all other devices on the
   * bus communicate at 100kHz then all other devices on the bus MUST
   * communicate at 100kHz.
   *
   * This API should be called before passing a `hal::can_transceiver`,
   * corrsponding to this can bus to a device driver for usage.
   *
   * @param p_hertz - baud rate in hertz
   * @throws hal::operation_not_supported if the baud rate is above or below
   * what the device can support.
   */
  void baud_rate(hal::u32 p_hertz)
  {
    driver_baud_rate(p_hertz);
  }

  /**
   * @brief Set the filter mode for the can bus
   *
   * @param p_accept - defines the set of messages that will be accepted. See
   * the `can_message_acceptance` enum class for details about each option and
   * what they do.
   */
  void filter_mode(can_message_acceptance p_accept)
  {
    driver_filter_mode(p_accept);
  }

  /**
   * @brief Register a callback invoked when the device enters bus-off
   *
   * The BUS-OFF state for CAN is denoted by the occurrence of too many
   * transmission errors (TEC > 255) causing the CAN controller to disconnect
   * from the bus to prevent further network disruption. During bus-off,
   * the node cannot transmit or receive any messages.
   *
   * On construction of the can driver, the device starts in the "bus-on" state
   * with no bus-off callback installed. After this callback has been invoked,
   * the `send()` API will throw the `hal::operation_not_permitted` exception
   * and `receive_count()` will not change until `bus_on()` is called.
   *
   * Use the static_ref overload to register for the rest of the program.
   *
   * @pre Not called from an interrupt handler or a callback.
   *
   * @param p_callback - the callback to invoke when the device enters bus-off
   * @return subscription - removes the callback when destroyed. Don't destroy
   * it in an interrupt handler or a callback.
   * @throws hal::subscription_busy - if a callback is already registered
   */
  subscription on_bus_off(can_bus_off_callback& p_callback
                          [[clang::lifetimebound]]) [[clang::lifetimebound]]
  {
    driver_on_bus_off(p_callback);
    return subscription::make<&can_bus_manager::driver_clear_bus_off>(*this);
  }

  /**
   * @brief Register a bus-off callback for the rest of the program
   *
   * The callback can't be removed or replaced.
   *
   * @pre Not called from an interrupt handler or a callback.
   *
   * @param p_callback - callback with static storage duration
   * @throws hal::subscription_busy - if a callback is already registered
   */
  void on_bus_off(static_ref<can_bus_off_callback> p_callback)
  {
    driver_on_bus_off(*p_callback);
  }

  /**
   * @brief Transition the CAN device from "bus-off" to "bus-on"
   *
   * Calling this function when the device is already "bus-on" will have no
   * effect. This function is not necessary to call after creating the CAN
   * driver as the driver should already be "bus-on" on creation.
   *
   * Can devices have two counters to determine system health. These two
   * counters are the "transmit error counter" and the "receive error counter".
   * Transmission errors can occur when the device attempts to communicate on
   * the bus and either does not get an acknowledge or sees an unexpected or
   * erroneous signal on the bus during its own transmission. When transmission
   * errors reach 255 counts, the device will go into the "bus-off" state.
   *
   * In the "bus-off" state, the CAN peripheral can no longer communicate on the
   * bus. Any calls to `send()` will throw the error
   * `hal::operation_not_permitted`. If this occurs, this function must be
   * called to re-enable bus communication.
   *
   */
  void bus_on()
  {
    driver_bus_on();
  }

protected:
  ~can_bus_manager() = default;

private:
  virtual void driver_baud_rate(hal::u32 p_hertz) = 0;
  virtual void driver_filter_mode(can_message_acceptance p_accept) = 0;
  /// Store the callback. Throw hal::subscription_busy if one is already
  /// registered.
  virtual void driver_on_bus_off(can_bus_off_callback& p_callback) = 0;
  /// Remove the callback. The interrupt can happen at any time, so remove it
  /// with a single word store or while the interrupt is disabled.
  virtual void driver_clear_bus_off() noexcept = 0;
  virtual void driver_bus_on() = 0;
};

/**
 * @brief Base interface for CAN message filtering
 *
 * Provides a generic mechanism for implementing CAN message filters that can
 * accept or reject messages based on a template parameter type. Implementations
 * must override the driver_allow method to handle the actual filtering logic.
 *
 * @tparam Allowed - The type of filtering criteria (e.g., u16 for ID, can_mask
 *                   for mask-based filtering, can_range for range-based
 *                   filtering)
 */
export template<typename Allowed>
class can_filter
{
public:
  /**
   * @brief Configure the filter acceptance criteria
   *
   * Updates the filter to accept messages matching the specified
   * criteria. If p_allowed is nullopt, the filter may be cleared or disabled
   * depending on the implementation.
   *
   * @param p_allowed - The filtering criteria; nullopt to clear the filter
   */
  void allow(std::optional<Allowed> p_allowed)
  {
    driver_allow(p_allowed);
  }

protected:
  ~can_filter() = default;

private:
  virtual void driver_allow(std::optional<Allowed>) = 0;
};

/**
 * @brief Standard CAN ID mask filter configuration
 *
 * Defines a mask-based filter for standard (11-bit) CAN message IDs using
 * an id value and a bit mask. A message matches the filter if:
 * (message_id & mask) == id
 *
 */
export struct can_mask
{
  /// Identifier whose selected bits must match.
  u16 id = 0;
  /// Bits of the received identifier to compare.
  u16 mask = 0;
  /// Compare filter configuration values.
  constexpr auto operator<=>(can_mask const&) const = default;
};

/**
 * @brief Extended CAN ID mask filter configuration
 *
 * Defines a mask-based filter for extended (29-bit) CAN message IDs using
 * an id value and a bit mask. A message matches the filter if:
 * (message_id & mask) == id
 *
 */
export struct can_mask_ext
{
  /// Identifier whose selected bits must match.
  u32 id = 0;
  /// Bits of the received identifier to compare.
  u32 mask = 0;
  /// Compare filter configuration values.
  constexpr auto operator<=>(can_mask_ext const&) const = default;
};

/**
 * @brief Standard CAN ID range filter configuration
 *
 * Defines a range-based filter for standard (11-bit) CAN message IDs using
 * lower and upper ID bounds (id_1 and id_2). A message matches the filter if:
 * id_1 <= message_id <= id_2
 *
 */
export struct can_range
{
  /// First identifier accepted by the range.
  u16 id_1 = 0;
  /// Last identifier accepted by the range.
  u16 id_2 = 0;
  /// Compare filter configuration values.
  constexpr auto operator<=>(can_range const&) const = default;
};

/**
 * @brief Extended CAN ID range filter configuration
 *
 * Defines a range-based filter for extended (29-bit) CAN message IDs using
 * lower and upper ID bounds (id_1 and id_2). A message matches the filter if:
 * id_1 <= message_id <= id_2
 *
 */
export struct can_range_ext
{
  /// First identifier accepted by the range.
  u32 id_1 = 0;
  /// Last identifier accepted by the range.
  u32 id_2 = 0;
  /// Compare filter configuration values.
  constexpr auto operator<=>(can_range_ext const&) const = default;
};

/**
 * @brief Filter accepting standard CAN message IDs
 *
 * Filters messages by single 11-bit CAN identifier values.
 */
export using can_id_filter = can_filter<u16>;

/**
 * @brief Filter accepting extended CAN message IDs
 *
 * Filters messages by single 29-bit extended CAN identifier values.
 */
export using can_id_ext_filter = can_filter<u32>;

/**
 * @brief Filter accepting standard CAN IDs using mask-based matching
 *
 * Filters messages by applying a bitwise mask to standard (11-bit) IDs.
 */
export using can_mask_filter = can_filter<can_mask>;

/**
 * @brief Filter accepting extended CAN IDs using mask-based matching
 *
 * Filters messages by applying a bitwise mask to extended (29-bit) IDs.
 */
export using can_mask_ext_filter = can_filter<can_mask_ext>;

/**
 * @brief Filter accepting standard CAN IDs within a range
 *
 * Filters messages by accepting those with standard (11-bit) IDs falling
 * within a specified range.
 */
export using can_range_filter = can_filter<can_range>;

/**
 * @brief Filter accepting extended CAN IDs within a range
 *
 * Filters messages by accepting those with extended (29-bit) IDs falling
 * within a specified range.
 */
export using can_range_ext_filter = can_filter<can_range_ext>;
}  // namespace hal::inline v5
