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

export module hal:units;

import std;

// Only SI, ISQ and angular units, not every mp-units system: every consumer
// rebuilds the interfaces of the modules it imports, and the full
// mp_units.systems is by far the slowest of them. Code that needs another
// system imports it alongside hal (mp_units.systems re-exports mp_units.si).
export import mp_units.core;
export import mp_units.si;

using namespace mp_units;
// using namespace mp_units::si::unit_symbols;

/**
 * @brief The foundation of libhal containing, interfaces, utilities and soft
 * drivers.
 *
 */
export namespace hal::inline v5 {

/// The standard time durations in libhal std::chrono::nanoseconds
using time_duration = std::chrono::nanoseconds;

/// Standard type for bytes in libhal.
/// Libhal does not use `std::byte` because it has a number of annoyances that
/// results in more verbose code, usually a lot of static_casts, without much
/// benefit. Thus hal::byte was created.
using byte = std::uint8_t;

// Shortened versions of the standard integers. Integer names adopted from the
// Rust and Zig.
/// Unsigned 8-bit integer.
using u8 = std::uint8_t;
/// Unsigned 16-bit integer.
using u16 = std::uint16_t;
/// Unsigned 32-bit integer.
using u32 = std::uint32_t;
/// Unsigned 64-bit integer.
using u64 = std::uint64_t;
/// Unsigned integer with pointer width.
using usize = std::uintptr_t;
/// Unsigned integer capable of holding a pointer.
using uptr = std::uintptr_t;

/// Signed 8-bit integer.
using i8 = std::int8_t;
/// Signed 16-bit integer.
using i16 = std::int16_t;
/// Signed 32-bit integer.
using i32 = std::int32_t;
/// Signed 64-bit integer.
using i64 = std::int64_t;
/// Signed integer with pointer width.
using isize = std::intptr_t;
/// Signed integer capable of holding a pointer.
using iptr = std::intptr_t;

/// Floating-point representation shared by physical quantity aliases.
using common_rep_t = float;

/// Type for frequency represented in hertz. We use u32 because sub 1-hertz
/// frequencies are seldom used in application. In general, the whole number
/// part of a frequency is more important than the decimal parts, so no need to
/// pay for floating point operations on frequency values.
using hertz = quantity<si::hertz, u32>;

/// Type for acceleration represented in the force applied by gravity at sea
/// level.
using acceleration = quantity<si::metre / pow<2>(si::second), common_rep_t>;
/// Velocity in metres per second.
using velocity = quantity<si::metre / si::second, common_rep_t>;

/// Type for current represented in amps.
using amperes = quantity<si::ampere, common_rep_t>;

/// Type for voltage represented in volts.
using volts = quantity<si::volt, common_rep_t>;

/// Type for temperature represented in kelvin.
using kelvin = quantity<si::kelvin, common_rep_t>;

/// Type for angle represented in proportion of a revolution.
using revolutions = quantity<angular::revolution, common_rep_t>;

/// Type for angular velocity represented in revolutions per second
using angular_velocity =
  quantity<angular::revolution / si::second, common_rep_t>;

/// Type for rotational velocity represented in RPMs (revolutions per minute).
using rpm = quantity<angular::revolution / si::minute, common_rep_t>;

/// Type for length represented in meters.
using meters = quantity<si::metre, common_rep_t>;

/// Type for magnetic field represented in gauss.
using teslas = quantity<si::tesla, common_rep_t>;

/// Type for torque represented in newton meters.
using newton_meter = quantity<si::newton * si::metre, common_rep_t>;

/**
 * @brief A value on a scale, from `lower` to `upper`
 *
 * Converts into a `hal::upercent` or `hal::spercent`, so an API that takes a
 * percentage can take a value in whatever range the caller has:
 *
 * ```cpp
 * channel.duty_cycle(hal::scale{ percent, 100 });       // 0 to 100
 * channel.duty_cycle(hal::scale{ pulse, 1000, 2000 });  // 1000 to 2000
 * motor.power(hal::scale{ adc, 0, 4095 });              // 0 is -100%, 4095
 * +100%
 * ```
 *
 * Use braces. Without a type, a scale holds `u16`s, the fastest to convert
 * on a 32-bit microcontroller: a multiply and a hardware divide, or a
 * multiply alone when the bounds are constants. A variable of another type
 * doesn't narrow into one silently: braces make that a compile error, so
 * other types are always spelled out. A `u32` or `i32` scale converts with
 * 64-bit math, and a `float` scale with floating point:
 *
 * ```cpp
 * hal::scale<hal::u32>{ ticks, ticks_per_period }
 * hal::scale<hal::i16>{ stick, -512, 511 }
 * hal::scale<float>{ volts, 0.0f, 3.3f }
 * ```
 *
 * A value outside the scale is clamped to it, and a scale whose upper bound
 * isn't above its lower bound converts to 0%.
 *
 * @tparam T - the type of the value and its bounds: an integer of 32 bits or
 * fewer, or a floating point type
 */
template<class T = u16>
  requires((std::integral<T> and (sizeof(T) <= 4)) or std::floating_point<T>)
struct scale
{
  /**
   * @brief A value on a scale from 0 to `p_upper`
   *
   * @param p_value - the value
   * @param p_upper - the top of the scale
   */
  // NOLINTNEXTLINE(bugprone-easily-swappable-parameters): read in this order
  constexpr scale(std::type_identity_t<T> p_value,
                  std::type_identity_t<T> p_upper) noexcept
    : value(p_value)
    , lower(0)
    , upper(p_upper)
  {
  }

  /**
   * @brief A value on a scale from `p_lower` to `p_upper`
   *
   * @param p_value - the value
   * @param p_lower - the bottom of the scale
   * @param p_upper - the top of the scale
   */
  // NOLINTNEXTLINE(bugprone-easily-swappable-parameters): read in this order
  constexpr scale(std::type_identity_t<T> p_value,
                  std::type_identity_t<T> p_lower,
                  std::type_identity_t<T> p_upper) noexcept
    : value(p_value)
    , lower(p_lower)
    , upper(p_upper)
  {
  }

  /// The value
  T value;
  /// The bottom of the scale: 0% for a `hal::upercent`, -100% for a
  /// `hal::spercent`
  T lower;
  /// The top of the scale: 100%
  T upper;
};

// The constructors take std::type_identity_t<T>, so these are the only guides:
// T is never deduced from the arguments.

/// Without a type, a scale holds `u16`s
template<class Value, class Upper>
scale(Value, Upper) -> scale<u16>;

/// Without a type, a scale holds `u16`s
template<class Value, class Lower, class Upper>
scale(Value, Lower, Upper) -> scale<u16>;

/**
 * @brief A percentage from 0% to 100%, as an unsigned integer from 0 to the
 * largest `T`
 *
 * APIs that take a percentage take one of these, such as
 * `hal::pwm16_channel::duty_cycle(hal::upercent16)`, and a caller can give it
 * whatever they have:
 *
 * ```cpp
 * channel.duty_cycle(0.25f);                     // a fraction, 0.0 to 1.0
 * channel.duty_cycle(hal::scale{ 25, 100 });     // a value on a scale
 * channel.duty_cycle(hal::upercent16(raw));      // already scaled: 0 to 65535
 * ```
 *
 * A fraction past 0.0 or 1.0 is clamped, NaN is 0%, and conversions round to
 * the nearest step. An integer doesn't convert by itself, so `duty_cycle(25)`
 * doesn't compile rather than meaning 25 of 65,535: construct one explicitly
 * from a number that is already scaled. A float known at compile time costs
 * nothing; one known only at run time needs floating point math, which on a
 * microcontroller without an FPU means about 1.7 kB of library code the first
 * time a program uses it.
 *
 * The layout is exactly one `T`, in the processor's own byte order, so an
 * array of these can be viewed with `std::as_bytes()` and handed to DMA as an
 * array of `T`. A bus device's format usually differs anyway, so its driver
 * builds its own bytes.
 *
 * @tparam T - the unsigned integer that holds it
 */
template<std::unsigned_integral T>
class upercent
{
public:
  /// The value for 100%
  static constexpr T full = std::numeric_limits<T>::max();

  /// 0%
  constexpr upercent() noexcept = default;

  /**
   * @brief A percentage that is already scaled: 0 to `full`
   *
   * @param p_value - 0 for 0% to `full` for 100%
   */
  constexpr explicit upercent(T p_value) noexcept
    : m_value(p_value)
  {
  }

  /**
   * @brief A fraction from 0.0 to 1.0
   *
   * @param p_fraction - the fraction. Past 0.0 or 1.0 it is clamped, and NaN
   * is 0%.
   */
  template<std::floating_point F>
  constexpr upercent(F p_fraction) noexcept
    : m_value(from_fraction(p_fraction))
  {
  }

  /**
   * @brief A value on a scale: `lower` is 0% and `upper` is 100%
   *
   * @param p_scale - the value and its scale
   */
  template<class U>
  constexpr upercent(scale<U> p_scale) noexcept
    : m_value(from_scale(p_scale))
  {
  }

  /// @return T - 0 for 0% to `full` for 100%
  [[nodiscard]] constexpr T value() const noexcept
  {
    return m_value;
  }

  /// Percentages are equal when their values are
  [[nodiscard]] constexpr bool operator==(upercent const&) const = default;

private:
  template<std::floating_point F>
  static constexpr T from_fraction(F p_fraction) noexcept
  {
    if (std::isnan(p_fraction) or (p_fraction <= F{ 0 })) {
      return 0;
    }
    if (p_fraction >= F{ 1 }) {
      return full;
    }
    return static_cast<T>((p_fraction * static_cast<F>(full)) + F{ 0.5 });
  }

  template<class U>
  static constexpr T from_scale(scale<U> p_scale) noexcept
  {
    if (not(p_scale.upper > p_scale.lower)) {
      return 0;
    }
    auto const value = std::clamp(p_scale.value, p_scale.lower, p_scale.upper);
    if constexpr (std::floating_point<U>) {
      // A NaN value passes through std::clamp, and from_fraction() makes it
      // 0%. A NaN bound already returned 0% above.
      return from_fraction((value - p_scale.lower) /
                           (p_scale.upper - p_scale.lower));
    } else {
      // 32-bit math when T and U fit, the hardware divide's width
      using wide = std::conditional_t<((sizeof(T) <= 2) and (sizeof(U) <= 2)),
                                      std::uint32_t,
                                      std::uint64_t>;
      // Never negative: the value is clamped to the scale. A signed bound
      // that wraps when cast still subtracts exactly, modulo 2^n.
      auto const steps = static_cast<wide>(static_cast<wide>(value) -
                                           static_cast<wide>(p_scale.lower));
      auto const span = static_cast<wide>(static_cast<wide>(p_scale.upper) -
                                          static_cast<wide>(p_scale.lower));
      return static_cast<T>(((steps * full) + (span / 2)) / span);
    }
  }

  T m_value = 0;
};

/**
 * @brief A percentage from -100% to 100%, as a signed integer from -largest
 * `T` to largest `T`
 *
 * The signed counterpart of `hal::upercent`, for values with a direction,
 * such as `hal::motor::power(hal::spercent16)`:
 *
 * ```cpp
 * motor.power(-0.5f);                        // a fraction, -1.0 to 1.0
 * motor.power(hal::scale{ adc, 0, 4095 });   // lower is -100%, upper 100%
 * motor.power(hal::spercent16(raw));         // already scaled
 * ```
 *
 * -100% and 100% are the same size, so -100% is `-full`. An already-scaled
 * value of `-full - 1`, the most negative `T`, is beyond -100%; drivers treat
 * it as -100%. Everything else matches `hal::upercent`: clamping, NaN as 0%,
 * rounding to the nearest step, no implicit conversion from an integer, and a
 * layout of exactly one `T` in the processor's own byte order.
 *
 * @tparam T - the signed integer that holds it
 */
template<std::signed_integral T>
class spercent
{
public:
  /// The value for 100%; -100% is `-full`
  static constexpr T full = std::numeric_limits<T>::max();

  /// 0%
  constexpr spercent() noexcept = default;

  /**
   * @brief A percentage that is already scaled: `-full` to `full`
   *
   * @param p_value - `-full` for -100%, 0 for 0% and `full` for 100%
   */
  constexpr explicit spercent(T p_value) noexcept
    : m_value(p_value)
  {
  }

  /**
   * @brief A fraction from -1.0 to 1.0
   *
   * @param p_fraction - the fraction. Past -1.0 or 1.0 it is clamped, and NaN
   * is 0%.
   */
  template<std::floating_point F>
  constexpr spercent(F p_fraction) noexcept
    : m_value(from_fraction(p_fraction))
  {
  }

  /**
   * @brief A value on a scale: `lower` is -100%, the middle 0% and `upper`
   * 100%
   *
   * @param p_scale - the value and its scale
   */
  template<class U>
  constexpr spercent(scale<U> p_scale) noexcept
    : m_value(from_scale(p_scale))
  {
  }

  /// @return T - `-full` for -100%, 0 for 0% and `full` for 100%
  [[nodiscard]] constexpr T value() const noexcept
  {
    return m_value;
  }

  /// Percentages are equal when their values are
  [[nodiscard]] constexpr bool operator==(spercent const&) const = default;

private:
  template<std::floating_point F>
  static constexpr T from_fraction(F p_fraction) noexcept
  {
    if (std::isnan(p_fraction)) {
      return 0;
    }
    auto const scaled =
      std::clamp(p_fraction, F{ -1 }, F{ 1 }) * static_cast<F>(full);
    return static_cast<T>(scaled + ((scaled < F{ 0 }) ? F{ -0.5 } : F{ 0.5 }));
  }

  template<class U>
  static constexpr T from_scale(scale<U> p_scale) noexcept
  {
    if (not(p_scale.upper > p_scale.lower)) {
      return 0;
    }
    auto const value = std::clamp(p_scale.value, p_scale.lower, p_scale.upper);
    if constexpr (std::floating_point<U>) {
      // A NaN value passes through std::clamp, and from_fraction() makes it
      // 0%. A NaN bound already returned 0% above.
      auto const fraction =
        (value - p_scale.lower) / (p_scale.upper - p_scale.lower);
      return from_fraction((fraction * U{ 2 }) - U{ 1 });
    } else {
      // 32-bit math when T and U fit, the hardware divide's width
      using wide = std::conditional_t<((sizeof(T) <= 2) and (sizeof(U) <= 2)),
                                      std::int32_t,
                                      std::int64_t>;
      auto const span = static_cast<wide>(static_cast<wide>(p_scale.upper) -
                                          static_cast<wide>(p_scale.lower));
      // -span at the lower bound, 0 in the middle, span at the upper bound
      auto const offset =
        static_cast<wide>(
          2 * (static_cast<wide>(value) - static_cast<wide>(p_scale.lower))) -
        span;
      auto const product = offset * full;
      // Round half away from 0, so the scale is symmetric about its middle
      auto const rounded = (product >= 0) ? ((product + (span / 2)) / span)
                                          : ((product - (span / 2)) / span);
      return static_cast<T>(rounded);
    }
  }

  T m_value = 0;
};

/// 0% to 100% in 0 to 255
using upercent8 = upercent<u8>;
/// 0% to 100% in 0 to 65,535
using upercent16 = upercent<u16>;
/// 0% to 100% in 0 to 4,294,967,295
using upercent32 = upercent<u32>;
/// -100% to 100% in -127 to 127
using spercent8 = spercent<i8>;
/// -100% to 100% in -32,767 to 32,767
using spercent16 = spercent<i16>;
/// -100% to 100% in -2,147,483,647 to 2,147,483,647
using spercent32 = spercent<i32>;

/**
 * @brief Set of possible pin mode resistor settings.
 *
 * See each enumeration to get more details about when and how these should be
 * used.
 *
 */
enum class pin_resistor : u8
{
  /// No pull up. This will cause the pin to float. This may be desirable if the
  /// pin has an external resistor attached or if the signal is sensitive to
  /// external devices like resistors.
  none = 0,
  /// Pull the pin down to devices GND. This will ensure that the voltage read
  /// by the pin when there is no signal on the pin is LOW (or false).
  pull_down,
  /// See pull down explanation, but in this case the pin is pulled up to VCC,
  /// also called VDD on some systems.
  pull_up,
};
}  // namespace hal::inline v5

// The percentages are part of the ABI and may be handed to DMA as their
// integers: exactly one integer each, in the processor's own byte order.
static_assert(sizeof(hal::upercent16) == sizeof(hal::u16));
static_assert(alignof(hal::upercent16) == alignof(hal::u16));
static_assert(std::is_standard_layout_v<hal::upercent16>);
static_assert(std::is_trivially_copyable_v<hal::upercent16>);
static_assert(sizeof(hal::upercent8) == sizeof(hal::u8));
static_assert(sizeof(hal::upercent32) == sizeof(hal::u32));
static_assert(sizeof(hal::spercent16) == sizeof(hal::i16));
static_assert(alignof(hal::spercent16) == alignof(hal::i16));
static_assert(std::is_standard_layout_v<hal::spercent16>);
static_assert(std::is_trivially_copyable_v<hal::spercent16>);
static_assert(sizeof(hal::spercent8) == sizeof(hal::i8));
static_assert(sizeof(hal::spercent32) == sizeof(hal::i32));
