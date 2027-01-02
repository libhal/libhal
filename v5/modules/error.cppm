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

export module hal:error;

import std;

import :units;

/**
 * @defgroup Error Error
 *
 */
namespace hal::inline v5 {
/// Terminate execution through the installed termination handler.
export [[noreturn]] inline void halt()
{
  while (true) {
    // Halt here forever. Keep this body empty: Clang deletes an infinite loop
    // whose body has statements but no side effects, even `continue;`, and
    // halt() would fall through into whatever code follows it. An empty body
    // with a constant condition is exempt (P2809).
  }
}

}  // namespace hal::inline v5

/**
 * @brief Error objects, templates, and constants.
 *
 */
namespace hal::error::inline v5 {
/**
 * @brief Used for defining static_asserts that should always fail, but only if
 * the static_assert line is hit via `if constexpr` control block. Prefer to NOT
 * use this directly but to use `invalid_option` instead
 *
 * @tparam options ignored by the application but needed to create a non-trivial
 * specialization of this class which allows its usage in static_assert.
 */
export template<auto... options>
struct invalid_option_t : std::false_type
{};
/**
 * @brief Helper definition to simplify the usage of invalid_option_t.
 *
 * @tparam options ignored by the application but needed to create a non-trivial
 * specialization of this class which allows its usage in static_assert.
 */
export template<auto... options>
inline constexpr bool invalid_option = invalid_option_t<options...>::value;
}  // namespace hal::error::inline v5

namespace hal::inline v5 {

/**
 * @brief This class is not constructable on purpose. Its only purpose is to be
 * compared to the hal::exception to ensure that the ABI of hal::exception stays
 * exactly the same from day one. This class should not be changed or modified
 * at any point in the code.
 *
 * The virtual destructor stands in for the vtable pointer that
 * hal::exception gets from deriving from std::exception.
 */
export class exception_abi_origin_v0
{
public:
  virtual ~exception_abi_origin_v0() = default;

private:
  exception_abi_origin_v0()
  {
    static_cast<void>(m_instance);
    static_cast<void>(m_error_code);
  }

  void const* m_instance = nullptr;
  // 0 means no std::errc applies
  // NOLINTNEXTLINE(bugprone-invalid-enum-default-initialization)
  std::errc m_error_code{};
};

/**
 * @ingroup Error
 * @brief Base exception class for all hal related exceptions
 *
 * Derives from std::exception, so `catch (std::exception const&)` also
 * catches libhal errors, and what() describes the error.
 */
export class exception : public std::exception
{
public:
  /// Construct an error with its category and originating object address.
  constexpr exception(std::errc p_error_code, void const* p_instance)
    : m_instance(p_instance)
    , m_error_code(p_error_code)
  {
  }

  /**
   * @brief address of the object that threw an exception
   *
   * If the exception was thrown by a function, this will be a nullptr. The
   * purpose of this field is to allow exception handlers additional insight
   * about what may have gone wrong with the system.
   *
   * Use cases:
   *
   *  1. Logging:
   *      a. Log the instance object address raw
   *      b. Use the instance address to determine which driver failed and
   *         craft a more accurate log message.
   *  2. Recovery:
   *      a. Compare the instance address against drivers which are known to
   *         throw recoverable errors. When the driver or object is found,
   *         perform operations on that driver to bring the system back into a
   *         normal state.
   *
   * NOTE: about using this for recovery. The instance address should not be
   * used directly but only with objects that are still accessible by the error
   * handler. This address should be used for lookup. DO NOT COST away the const
   * or C-cast this into an object for use. If the object you mean to manipulate
   * is not at least within the scope catch handler, then the lifetime of that
   * object cannot be guaranteed and is considered the strongest form of UB.
   *
   */
  [[nodiscard]] void const* instance() const
  {
    return m_instance;
  }

  /**
   * @brief Convert this exception to the closest C++ error code
   *
   * Main Use Case: Translation from C++ exceptions to C error codes
   *
   * Lets consider a situation when a C++ program must interface with C code or
   * code that uses a C API to operate. Normally C++ code calls C code, but if
   * C++ code is given to a C API like a callback and that C api expects an
   * error code back for its own error handling purposes, this class function
   * provides that error code. Simply catch the hal::exception, and return an
   * error code. Perform any other recovery or handling required to make the
   * system perform as expected.
   *
   * Other use cases:
   *
   * 1. Logging
   *
   * Log the error code value (or the stringified version) of this exception to
   * alert developers of the kind of underlying exception that was thrown.
   *
   * 2. Recovery
   *
   * This can technically be used for recovery, but it is HIGHLY RECOMMENDED to
   * use the derived classes in their own catch blocks to recover from a
   * specific error rather than using the base class and extracting its error
   * code.
   *
   * @return std::errc - error code represented by the exception
   */
  [[nodiscard]] std::errc error_code() const
  {
    return m_error_code;
  }

  /**
   * @brief Name of the exception
   *
   * Each derived exception overrides this with its own name, so only the
   * names of exceptions a program actually throws end up in it.
   *
   * @return char const* - a string with static storage duration
   */
  [[nodiscard]] char const* what() const noexcept override
  {
    return "hal::exception";
  }

private:
  void const* m_instance = nullptr;
  // 0 means no std::errc applies
  // NOLINTNEXTLINE(bugprone-invalid-enum-default-initialization)
  std::errc m_error_code{};
};

static_assert(sizeof(exception_abi_origin_v0) == sizeof(exception));

// Disabled for now with the "&& 0" as it seems to fail on GCC 12.3.
#if __cpp_lib_is_layout_compatible == 201907L && 0
static_assert(std::is_layout_compatible<exception_abi_origin_v0, exception>,
              "The ABI memory layout of ");
#endif

/**
 * @ingroup Error
 * @brief Raised when an device was expected to exist and did not
 *
 * # How to recover from this?
 *
 * ## 1. Scanning
 *
 * Lets consider I2C. A developer may want a system that can scan a bus for
 * devices and determine if a device is present. Normally, in I2C, devices will
 * acknowledge the i2c bus controller if they see their address on the bus. So
 * this is a rare type of error. But when scanning, its quite common as many of
 * the available addresses will not have devices to listen on them. In this
 * case, the error can be handled locally to the call and each call that does
 * not result in an exception is an address with a device.
 *
 * ## 2. Polling after reset
 *
 * Lets consider I2C. In this situation, lets consider a device that must be
 * reset in order for a configuration setting to be used. In this situation, a
 * driver may have to poll on a device, attempting to get it to acknowledge it
 * before it can use the device. This happens when a driver resets a device
 * before configuring it to put it in a known state. This could also happen for
 * drivers that determine that the ROM settings of a device are not configured
 * to a stat that it can handle, it modifies the ROM and then requests a
 * software reset of the device.
 *
 * To handle this, simply do:
 *
 * ```
 * for (int i = 0; i < number_of_attempts; i++) {
 *    try {
 *      hal::read(i2c, m_address, buffer);
 *    } catch (const hal::no_such_device&) {
 *      continue;
 *    }
 * }
 * ```
 *
 * or use `hal::probe(i2c)` in the while loop that performs the try catch for
 * you and returns a bool if it was successfully able to communicate with the
 * device.
 *
 * ## 3. Temporary/Intermittent
 *
 * There are some cases where communication with a device is intermittent in
 * nature. In these cases, such an exception is temporary in nature and another
 * attempt at communication should work appropriately. In these situations,
 * drivers should either handle the error locally and poll on the device to
 * until it ACKs or until a timeout time. The user may request at the
 * construction of the object to skip catching the error and allow it propagate
 * out of the driver such that user code can handle.
 *
 * ## 4. Else, not recoverable
 *
 * If none of the above apply to your application, this error is considered,
 * generally non-recoverable and will terminate your application. This would be
 * an unexpected bug due to hardware misconfiguration or some runtime hardware
 * fault.
 */
export struct no_such_device : public exception
{
  /**
   * @brief Construct a new timed_out exception
   *
   * @param p_address - the address of the device represented in 32-bits. For
   * I2C this can be the 7-bit device address.
   * @param p_instance - must point to the instance of the driver that threw
   * this exception.
   */
  constexpr no_such_device(u32 p_address, void const* p_instance)
    : exception(std::errc::no_such_device, p_instance)
    , address(p_address)
  {
  }

  /// @return char const* - "hal::no_such_device"
  [[nodiscard]] char const* what() const noexcept final
  {
    return "hal::no_such_device";
  }

  /// Address at which no device responded.
  u32 address;
};

/**
 * @ingroup Error
 * @brief Raised to indicate an issue with low level I/O
 *
 * I/O errors are error at a low fundamental level. For I2C that could mean that
 * the signals it saw on the bus did not align with the protocol. This exception
 * is reserved for errors that can be detected that are purely a hardware
 * communication error in nature. This are usually considered NOT recoverable.
 *
 * Unless the system, application, or developer understands exactly how to
 * recover from this error, this error should be allowed to terminate the
 * application. Systems should be designed to use an appropriate terminate
 * handler to manage what happens during termination and attempt to put the
 * system in a reliable or safe state.
 *
 * In very specific niche situations could this be recoverable. Such as testing
 * a system to determine the maximum clock rate before data corruption
 * begins to occur.
 *
 */
export struct io_error : public exception
{
  /**
   * @brief Construct a new timed_out exception
   *
   * @param p_instance - must point to the instance of the driver that threw
   * this exception. If this was thrown from a free function pass nullptr.
   */
  io_error(void const* p_instance)
    : exception(std::errc::io_error, p_instance)
  {
  }

  /// @return char const* - "hal::io_error"
  [[nodiscard]] char const* what() const noexcept final
  {
    return "hal::io_error";
  }
};

/**
 * @ingroup Error
 * @brief Raised when a resource is unavailable but another attempt may work
 *
 * # When to raise this
 *
 * Raise this when an operation can't have a resource right now, and may if it
 * is tried again later. Raise it at once, without waiting for the resource or
 * trying again, so that the caller decides how long to wait and how often to
 * try. Contention inside this program, such as a resource held by another
 * driver object or a driver already in use by another thread, raises
 * `hal::device_or_resource_busy` instead. Don't raise this when trying again
 * can't succeed, such as when every resource of a kind has been claimed.
 *
 * For example, a bus that more than one controller can drive, such as I2C,
 * raises this when it can't have the bus: the bus was busy when the operation
 * started, or the hardware reports that another controller won arbitration,
 * because both started at the same time and the other one took the bus.
 * Nothing more of the operation is sent. A bus error the hardware reports
 * raises `hal::io_error` instead.
 *
 * # How to recover from this?
 *
 * This isn't an error by itself. Wait, for example by sleeping, then try
 * again. A resource that stays unavailable for longer than the application
 * expects is a fault, since the driver can't always tell why it is
 * unavailable. For example, hardware can't tell another I2C controller using
 * the bus apart from a device holding a line low. Handle such a fault as you
 * would `hal::io_error`. On an I2C bus with only one controller, nothing else
 * should hold the bus, so that can be soon, even the first time.
 */
export struct resource_unavailable_try_again : public exception
{
  /**
   * @brief Construct a new resource_unavailable_try_again exception
   *
   * @param p_instance - must point to the instance of the driver that threw
   * this exception.
   */
  resource_unavailable_try_again(void const* p_instance)
    : exception(std::errc::resource_unavailable_try_again, p_instance)
  {
  }

  /// @return char const* - "hal::resource_unavailable_try_again"
  [[nodiscard]] char const* what() const noexcept final
  {
    return "hal::resource_unavailable_try_again";
  }
};

/**
 * @ingroup Error
 * @brief Raised when a hardware resource is in use and cannot be acquired.
 *
 * # When to Raise this
 *
 * This exception should be raised when application code attempts to construct
 * or acquire a hardware resource that is already in use by another driver
 * object, or starts an operation on a driver while another is still running,
 * for example from a second thread.
 *
 * # How to recover from this?
 *
 * ## 1. Use an alternative resource
 *
 * If an alternative resource exists that the application an take advantage of,
 * then the application can catch this exception and attempt to acquire the
 * alternative resource.
 *
 * For example, consider `hal::can_identifier_filter` and
 * `hal::can_mask_filter`. One could use a mask filter in place of an identifier
 * filter. If an attempt to acquire an identifier filter fails, then the code
 * could fallback to acquiring a mask filter.
 *
 * ## 2. Otherwise, this is a runtime bug
 *
 * If none of the above apply to your application, then this exception is
 * considered a bug in the application. The application should handle this error
 * as it would any other bugs in the application.
 */
export struct device_or_resource_busy : public exception
{
  /// Associate this error with the object that raised it.
  device_or_resource_busy(void const* p_instance)
    : exception(std::errc::device_or_resource_busy, p_instance)
  {
  }

  /// @return char const* - "hal::device_or_resource_busy"
  [[nodiscard]] char const* what() const noexcept final
  {
    return "hal::device_or_resource_busy";
  }
};

/**
 * @ingroup Error
 * @brief Raised when an operation doesn't finish, or stops making progress,
 * within a time limit
 *
 * Time outs can be generated from time sources such as a hal::steady_clock or
 * hal::timer as well as external sources such as an interrupt or input pin.
 *
 * NOTE: Do not throw exceptions in an interrupt context! Interrupts have
 * priority over the entire scheduler and must be made to be as small as
 * possible. If an interrupt is needed to signal a timeout, the interrupt should
 * set a some flag, signal, semaphore etc that indicates to the application that
 * something is done.
 *
 * # How do to recover from this?
 *
 * ## 1. Context Required
 *
 * This entirely depends on your application. If a timeout is too small, it may
 * not give calling code enough time to perform the operation. But in many
 * cases, the meaning of a timeout depends on the operation that was called. The
 * caller should have context for what a timeout means. If the calling function
 * does not know how to handle a timeout with its level context, it should
 * inform the developer via documentation that its functions can throw a
 * hal::timed_out exception and what it means.
 *
 */
export struct timed_out : public exception
{
  /**
   * @brief Construct a new timed_out exception
   *
   * @param p_instance - must point to the instance of the driver timed out. If
   * the timeout occurred from a free function, pass nullptr.
   * @param p_progress - how far the operation got before it stalled, in the
   * units its interface defines, at least. Zero if the thrower doesn't say.
   */
  timed_out(void const* p_instance, u32 p_progress = 0)
    : exception(std::errc::timed_out, p_instance)
    , progress(p_progress)
  {
  }

  /// @return char const* - "hal::timed_out"
  [[nodiscard]] char const* what() const noexcept final
  {
    return "hal::timed_out";
  }

  /// How far the operation got before it stalled, in the units its interface
  /// defines, such as bytes transferred: at least this far. The next unit may
  /// or may not have completed. Zero if the thrower doesn't say.
  u32 progress;
};

/**
 * @ingroup Error
 * @brief Raised when a receiver that had answered stops accepting an operation
 *
 * The name comes from POSIX's `EPIPE`: a write to something that no longer
 * reads what is written to it.
 *
 * # When to raise this
 *
 * Raise this when a receiver answered and then refused what came next. The
 * operation stops, and nothing more of it is sent. A receiver that never
 * answered raises `hal::no_such_device` instead.
 *
 * For example, an I2C device that acknowledged its address raises this when it
 * doesn't acknowledge a byte written to it.
 *
 * # How to recover from this?
 *
 * Only the code that knows the receiver can tell why it refused, so the driver
 * for that device handles this, using the receiver's documentation:
 *
 * - The receiver is busy. Despite the name, this can be temporary: wait, then
 *   try again.
 * - The receiver can't accept any more. `progress` says how much it took, so
 *   the rest can be sent later, in smaller pieces.
 * - The receiver doesn't understand what it was sent. This is usually a bug, or
 *   a sign that the receiver isn't the device it was expected to be.
 */
export struct broken_pipe : public exception
{
  /**
   * @brief Construct a new broken_pipe exception
   *
   * @param p_instance - must point to the instance of the driver that threw
   * this exception.
   * @param p_progress - how far the operation got before the receiver refused
   * it, in the units its interface defines.
   */
  broken_pipe(void const* p_instance, u32 p_progress)
    : exception(std::errc::broken_pipe, p_instance)
    , progress(p_progress)
  {
  }

  /// @return char const* - "hal::broken_pipe"
  [[nodiscard]] char const* what() const noexcept final
  {
    return "hal::broken_pipe";
  }

  /// How far the operation got before the receiver refused it, in the units
  /// its interface defines, such as bytes accepted.
  u32 progress;
};

/**
 * @ingroup Error
 * @brief Raised exclusively when a driver cannot configure itself based on the
 * settings passed to it.
 *
 * # How do to recover from this?
 *
 * ## 1. Adjust settings at runtime if applicable
 *
 * This option requires the settings for a driver to be fluid. In most cases, a
 * configuration is a HARD requirement and cannot be simply adjusted to get the
 * code to work. But in some cases, settings can be adjusted such as an spi
 * clock rate. Most devices can deal with a wide range of clock rates for spi,
 * so adjusting the clock rate could work if the application can handle this
 * change as well.
 *
 * ## 2. Else?
 *
 * Normally, the configuration settings of an application are determined early
 * at boot. So if a driver was expected to work with a specific setting such as
 * a baud rate for hal::serial, but it could not achieve that rate due to the
 * peripheral clock rate being too low or an overall limitation on the hardware,
 * then the application was never valid to begin with. This is then would be
 * considered a bug and NOT RECOVERABLE. Either the code must be modified or the
 * hardware changed to resolve this error.
 *
 * # How to Log this?
 *
 * Get the address of the offending object using the `instance()` function
 * and compare it to the series of objects used within the try block and log a
 * message for any object in the try that matches the instance address. If the
 * settings are also accessible and within scope, that can be logged as well to
 * inform a user of the application what went wrong and for what driver.
 *
 */
export struct operation_not_supported : public exception
{
  /**
   * @brief Construct a new operation_not_supported exception
   *
   * @param p_instance - must point to the instance of the driver that could not
   * be configured with the configuration settings passed to it.
   */
  operation_not_supported(void const* p_instance)
    : exception(std::errc::operation_not_supported, p_instance)
  {
  }

  /// @return char const* - "hal::operation_not_supported"
  [[nodiscard]] char const* what() const noexcept final
  {
    return "hal::operation_not_supported";
  }
};

/**
 * @ingroup Error
 * @brief Raised when an operation could not be performed because it is no
 * longer permitted to use a resource.
 *
 * # How do to recover from this?
 *
 * ## 1. hal::can
 *
 * See the API docs for `hal::can::bus_on()` and `hal::can::send()` for details
 * on how to recover from this. It will explain in detail how to recover from
 * this situation.
 *
 * ## 2. Else?
 *
 * This would be context specific and the API that throws this error should
 * explain why the operation is not permitted and how to allow the operation to
 * become permitted.
 *
 */
export struct operation_not_permitted : public exception
{
  /// Associate this error with the object that raised it.
  operation_not_permitted(void const* p_instance)
    : exception(std::errc::operation_not_permitted, p_instance)
  {
  }

  /// @return char const* - "hal::operation_not_permitted"
  [[nodiscard]] char const* what() const noexcept final
  {
    return "hal::operation_not_permitted";
  }
};

/**
 * @ingroup Error
 * @brief Raised when an input passed to a function is outside the domain of the
 * function.
 *
 * Thrown by interfaces and drivers with necessarily unbounded inputs. For
 * example, hal::servo takes a position variable centered at a zero position. A
 * servo will have a bounded range. But servos also have a variety of possible
 * ranges and thus the interface must allow for an unbounded set of input
 * positions. When an input position is given that exceeds what the servo can
 * perform, it raises this exception.
 *
 * # How to recover from this?
 *
 * TBD: but in most cases this is a bug in the application and not recoverable.
 * In general, this is only recoverable if an application is trying to determine
 * the bounds of a servo.
 */
export struct argument_out_of_domain : public exception
{
  /// Associate this error with the object that raised it.
  argument_out_of_domain(void const* p_instance)
    : exception(std::errc::argument_out_of_domain, p_instance)
  {
  }

  /// @return char const* - "hal::argument_out_of_domain"
  [[nodiscard]] char const* what() const noexcept final
  {
    return "hal::argument_out_of_domain";
  }
};

/**
 * @ingroup Error
 * @brief Raised when a message, packet, or payload is greater than what can be
 * sent.
 *
 * # How do to recover from this?
 *
 * ## Attempt Largest Packet Size, Trim & Retry
 *
 * This error can be recovered from by catching the exception and using the
 * `max_size` field to split your packets into smaller chunks and then calling
 * the API with each chunk in order.
 *
 * A good policy for using libhal libraries is to ask for forgiveness not
 * permission. Meaning attempt to send the greatest amount of data at once and
 * see if you can get away with it. Wrap such calls to send/transfer like APIs
 * with a catch for this exception type and use it to determine the new largest
 * packet size to send.
 *
 */
export struct message_size : public exception
{
  /// Record the supported message size and originating object.
  message_size(u32 p_max_size, void const* p_instance)
    : exception(std::errc::message_size, p_instance)
    , max_size(p_max_size)
  {
  }

  /// @return char const* - "hal::message_size"
  [[nodiscard]] char const* what() const noexcept final
  {
    return "hal::message_size";
  }

  /// Largest message size supported by the operation.
  u32 max_size;
};

/**
 * @ingroup Error
 * @brief Raised when data was lost because it arrived faster than it was read
 *
 * The name comes from POSIX's `ENOBUFS`: there was no space left to store the
 * data.
 *
 * # When to raise this
 *
 * Raise this when data that the caller asked for is gone, because the buffer
 * between its source and the caller was full. Either new data overwrote it, or
 * it was never stored.
 *
 * For example, a serial port keeps storing bytes in its receive buffer while
 * the program does something else. Code that reads those bytes in order raises
 * this when the next one has been overwritten.
 *
 * Data that was damaged or lost on its way to the device raises `hal::io_error`
 * instead. A message that can never fit raises `hal::message_size`.
 *
 * # How to recover from this?
 *
 * The lost data can't be read again, but the device still works:
 *
 * - Skip to a place where the data makes sense again, such as the start of the
 *   next message, and continue there.
 * - If the data came from a device that answers requests, ask for it again.
 *
 * If this happens often, read more often, use a larger buffer, or make the
 * source send less.
 */
export struct no_buffer_space : public exception
{
  /**
   * @brief Construct a new no_buffer_space exception
   *
   * @param p_instance - must point to the instance of the driver that threw
   * this exception. If this was thrown from a free function pass nullptr.
   */
  no_buffer_space(void const* p_instance)
    : exception(std::errc::no_buffer_space, p_instance)
  {
  }

  /// @return char const* - "hal::no_buffer_space"
  [[nodiscard]] char const* what() const noexcept final
  {
    return "hal::no_buffer_space";
  }
};

/**
 * @ingroup Error
 * @brief Raised when an operation is attempted on an unestablished connection.
 *
 * This error is typically encountered in network programming, serial
 * communication, or other contexts where a logical or physical connection is
 * required before communication can occur. It signifies that the connection
 * expected for the operation is not currently established.
 *
 * # How to recover from this?
 *
 * ## Check Connection Status, Re-establish & Retry
 *
 * Recovery from this error involves ensuring that the connection has been
 * successfully established before retrying the operation. This might include:
 *
 * - Checking the connection status through appropriate API calls.
 * - Attempting to re-establish the connection using the connection setup or
 *   initialization function.
 * - Once the connection is confirmed or successfully re-established, retry the
 *   failed operation.
 *
 * It's advisable to implement a robust error handling mechanism that includes
 * connection status checks, retries with exponential backoff, and clear
 * feedback to the user or system when a connection cannot be established within
 * a reasonable amount of attempts.
 *
 */
export struct not_connected : public exception
{
  /// Associate this error with the object that raised it.
  not_connected(void const* p_instance)
    : exception(std::errc::not_connected, p_instance)
  {
  }

  /// @return char const* - "hal::not_connected"
  [[nodiscard]] char const* what() const noexcept final
  {
    return "hal::not_connected";
  }
};

/**
 * @ingroup Error
 * @brief Raised when the error does not match any known or expected error from
 * a device or system.
 *
 * This error should ONLY be used when a system returns an error code that is
 * not apart of a defined list of expected errors. For example, lets consider a
 * C api that returns an int from 0 to 5 and each is mapped to a specific error.
 * Now lets consider that the API is called and the number 18375 is returned. In
 * this case, this is an unknown error value and thus this exception can be
 * thrown.
 *
 * If this is not the case, use any other hal::exception that fits.
 */
export struct unknown : public exception
{
  /// Associate this error with the object that raised it.
  unknown(void const* p_instance)
    // 0 means no std::errc applies
    // NOLINTNEXTLINE(bugprone-invalid-enum-default-initialization)
    : exception(std::errc{}, p_instance)
  {
  }

  /// @return char const* - "hal::unknown"
  [[nodiscard]] char const* what() const noexcept final
  {
    return "hal::unknown";
  }
};

/**
 * @ingroup Error
 * @brief Raised when an API attempts to access elements outside of a container
 * or resource.
 *
 */
export struct out_of_range : public exception
{
  /// Index and capacity associated with an invalid access.
  struct info
  {
    /// Index that was requested.
    usize m_index;
    /// Number of accessible elements.
    usize m_capacity;
  };

  /// Record the invalid access and originating object.
  out_of_range(void const* p_instance, info p_info)
    : exception(std::errc::invalid_argument, p_instance)
    , m_info(p_info)
  {
  }

  /// @return char const* - "hal::out_of_range"
  [[nodiscard]] char const* what() const noexcept final
  {
    return "hal::out_of_range";
  }

  /// Details of the out-of-range access.
  info m_info;
};
}  // namespace hal::inline v5
