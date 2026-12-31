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
namespace hal::inline v5 {

/// The standard time durations in libhal std::chrono::nanoseconds
export using time_duration = std::chrono::nanoseconds;

/// Standard type for bytes in libhal.
/// Libhal does not use `std::byte` because it has a number of annoyances that
/// results in more verbose code, usually a lot of static_casts, without much
/// benefit. Thus hal::byte was created.
export using byte = std::uint8_t;

// Shortened versions of the standard integers. Integer names adopted from the
// Rust and Zig.
/// Unsigned 8-bit integer.
export using u8 = std::uint8_t;
/// Unsigned 16-bit integer.
export using u16 = std::uint16_t;
/// Unsigned 32-bit integer.
export using u32 = std::uint32_t;
/// Unsigned 64-bit integer.
export using u64 = std::uint64_t;
/// Unsigned integer with pointer width.
export using usize = std::uintptr_t;
/// Unsigned integer capable of holding a pointer.
export using uptr = std::uintptr_t;

/// Signed 8-bit integer.
export using i8 = std::int8_t;
/// Signed 16-bit integer.
export using i16 = std::int16_t;
/// Signed 32-bit integer.
export using i32 = std::int32_t;
/// Signed 64-bit integer.
export using i64 = std::int64_t;
/// Signed integer with pointer width.
export using isize = std::intptr_t;
/// Signed integer capable of holding a pointer.
export using iptr = std::intptr_t;

/// Type for frequency represented in hertz. We use u32 because sub 1-hertz
/// frequencies are seldom used in application. In general, the whole number
/// part of a frequency is more important than the decimal parts, so no need to
/// pay for floating point operations on frequency values.
export using hertz = quantity<si::hertz, u32>;

/**
 * @brief Standard gravity, g, exactly 9.80665 m/s²
 *
 * The unit accelerometer datasheets give their sensitivity in. mp-units has
 * standard gravity only as a constant, which can't take an SI prefix, so
 * libhal defines it as a unit.
 *
 * Its symbol is a plain `g`, as datasheets write it, so it prints with any
 * font. That is also the gram's symbol: printed alone, the unit is only clear
 * from its context.
 */
export inline constexpr struct standard_gravity final
  : named_unit<"g",
               mag_ratio<980'665, 100'000> * si::metre / square(si::second)>
{
} standard_gravity;  ///< The standard gravity unit, for `si::micro<>`

// Sensor readings and servo commands: whole numbers of a small unit in an
// i64. Each holds about ±9.2 × 10¹² of the base unit in steps of one micro
// unit (one nano unit for the magnetometer), so a reading, the product of two
// readings and a long running total don't overflow. Divide them only by
// constants: dividing an i64 by a value known only at run time is slow on
// 32-bit microcontrollers.

/// Current in whole microamperes
export using microamperes = quantity<si::micro<si::ampere>, i64>;
/// Voltage in whole microvolts
export using microvolts = quantity<si::micro<si::volt>, i64>;
/// Length in whole micrometers
export using micrometers = quantity<si::micro<si::metre>, i64>;
/// Angular velocity in whole microdegrees per second
export using microdegrees_per_second =
  quantity<si::micro<angular::degree> / si::second, i64>;
/// Acceleration in whole millionths of standard gravity (µg)
export using micro_gravity = quantity<si::micro<standard_gravity>, i64>;
/// Magnetic flux density in whole nanoteslas
export using nanoteslas = quantity<si::nano<si::tesla>, i64>;
/// Angle in whole microdegrees, up to about ±25.6 billion turns
export using microdegrees = quantity<si::micro<angular::degree>, i64>;
/// Torque in whole micronewton meters
export using micronewton_meters =
  quantity<si::micro<si::newton> * si::metre, i64>;
/// Pressure in whole micropascals: one standard atmosphere is
/// 101,325,000,000 µPa
export using micropascals = quantity<si::micro<si::pascal>, i64>;
/// Temperature in whole nanokelvin, counted from absolute zero: 0 °C is
/// 273,150,000,000 nK, and the largest value is about 9.2 billion K. Kelvin
/// is an offset unit in mp-units, so `value * unit` doesn't work. Construct one
/// with `hal::celsius()`, or with `mp_units::delta<si::nano<si::kelvin>>()`.
export using nanokelvin = quantity<si::nano<si::kelvin>, i64>;

/**
 * @brief 0 °C as a temperature reading: 273,150,000,000 nK
 *
 * `hal::celsius()` makes a reading from any other temperature.
 */
export inline constexpr nanokelvin zero_celsius =
  (si::ice_point + delta<si::degree_Celsius>(i64{ 0 }))
    .quantity_from(si::absolute_zero);

/**
 * @brief A difference between two temperatures, in degrees Celsius
 *
 * Add it to a temperature, or subtract it from one. A difference of 1 °C is
 * 1 K, so this doesn't add the 273.15 K between 0 °C and absolute zero. Use
 * `hal::celsius()` for a temperature.
 *
 * ```cpp
 * // Turn the fan off once it's 5 °C colder than the limit
 * if (sensor.read() < (limit - hal::celsius_difference(5))) {
 *   fan.level(false);
 * }
 * ```
 *
 * @param p_degrees - whole degrees Celsius, up to about ±9.2 billion
 * @return the difference in nanokelvin
 */
export [[nodiscard]] constexpr nanokelvin celsius_difference(
  std::integral auto p_degrees)
{
  constexpr i64 nanokelvin_per_degree = 1'000'000'000;
  return delta<si::nano<si::kelvin>>(static_cast<i64>(p_degrees) *
                                     nanokelvin_per_degree);
}

/**
 * @brief A difference between two temperatures, with a fraction of a degree
 *
 * Only takes constants. The compiler calculates the result, so the program does
 * no floating point math. A driver can multiply the step of its sensor by a raw
 * reading:
 *
 * ```cpp
 * constexpr hal::nanokelvin step = hal::celsius_difference(0.0625);
 * return hal::zero_celsius + (raw * step);
 * ```
 *
 * @param p_degrees - degrees Celsius, up to about ±9.2 billion
 * @return the difference, rounded to the nearest nanokelvin
 */
export [[nodiscard]] consteval nanokelvin celsius_difference(double p_degrees)
{
  double const value = p_degrees * 1e9;
  double const half = (value < 0) ? -0.5 : 0.5;
  return delta<si::nano<si::kelvin>>(static_cast<i64>(value + half));
}

/**
 * @brief A temperature in degrees Celsius as a temperature reading
 *
 * Compare it with a reading, or return it from a driver:
 *
 * ```cpp
 * if (sensor.read() > hal::celsius(30)) {
 *   fan.level(true);
 * }
 * ```
 *
 * `hal::to_celsius()` converts a reading back. Use
 * `hal::celsius_difference()` for how much warmer or colder something is.
 *
 * @param p_degrees - whole degrees Celsius, up to about ±8.9 billion
 * @return the temperature in nanokelvin, counted from absolute zero
 */
export [[nodiscard]] constexpr nanokelvin celsius(std::integral auto p_degrees)
{
  return zero_celsius + celsius_difference(p_degrees);
}

/**
 * @brief A temperature with a fraction of a degree as a temperature reading
 *
 * Only takes constants. The compiler calculates the result, so the program does
 * no floating point math:
 *
 * ```cpp
 * if (sensor.read() > hal::celsius(37.5)) {
 *   fan.level(true);
 * }
 * ```
 *
 * @param p_degrees - degrees Celsius, up to about ±8.9 billion
 * @return the temperature, rounded to the nearest nanokelvin
 */
export [[nodiscard]] consteval nanokelvin celsius(double p_degrees)
{
  return zero_celsius + celsius_difference(p_degrees);
}

/// The number types a sensor reading converts to: integers round to the
/// nearest step, floating point keeps the fraction
export template<class Rep>
concept sensor_conversion_rep = std::integral<Rep> or std::floating_point<Rep>;
}  // namespace hal::inline v5

namespace hal::detail::inline v5 {
/**
 * @brief p_value × p_numerator / p_denominator as `Rep`
 *
 * Integers round half away from zero. If the numerator and the denominator are
 * constants, the compiler can turn the division into cheaper operations.
 */
template<class Rep>
[[nodiscard]] constexpr Rep rescale(i64 p_value,
                                    i64 p_numerator,
                                    i64 p_denominator)
{
  if constexpr (std::floating_point<Rep>) {
    return static_cast<Rep>(p_value) *
           (static_cast<Rep>(p_numerator) / static_cast<Rep>(p_denominator));
  } else {
    auto const product = p_value * p_numerator;
    auto const half = p_denominator / 2;
    auto const rounded = (product >= 0) ? (product + half) : (product - half);
    return static_cast<Rep>(rounded / p_denominator);
  }
}
}  // namespace hal::detail::inline v5

namespace hal::inline v5 {
/**
 * @brief A current in amperes
 *
 * @tparam Rep - `hal::i64` (the default) rounds to whole amperes; `float`
 * keeps the fraction
 * @param p_current - a reading
 * @return the current in amperes
 */
export template<sensor_conversion_rep Rep = i64>
[[nodiscard]] constexpr quantity<si::ampere, Rep> to_amperes(
  microamperes p_current)
{
  return detail::rescale<Rep>(
           p_current.numerical_value_in(p_current.unit), 1, 1'000'000) *
         si::ampere;
}

/**
 * @brief A current in milliamperes
 *
 * @tparam Rep - `hal::i64` (the default) rounds to whole milliamperes;
 * `float` keeps the fraction
 * @param p_current - a reading
 * @return the current in milliamperes
 */
export template<sensor_conversion_rep Rep = i64>
[[nodiscard]] constexpr quantity<si::milli<si::ampere>, Rep> to_milliamperes(
  microamperes p_current)
{
  return detail::rescale<Rep>(
           p_current.numerical_value_in(p_current.unit), 1, 1'000) *
         si::milli<si::ampere>;
}

/**
 * @brief A voltage in volts
 *
 * @tparam Rep - `hal::i64` (the default) rounds to whole volts; `float`
 * keeps the fraction
 * @param p_voltage - a reading
 * @return the voltage in volts
 */
export template<sensor_conversion_rep Rep = i64>
[[nodiscard]] constexpr quantity<si::volt, Rep> to_volts(microvolts p_voltage)
{
  return detail::rescale<Rep>(
           p_voltage.numerical_value_in(p_voltage.unit), 1, 1'000'000) *
         si::volt;
}

/**
 * @brief A voltage in millivolts
 *
 * @tparam Rep - `hal::i64` (the default) rounds to whole millivolts; `float`
 * keeps the fraction
 * @param p_voltage - a reading
 * @return the voltage in millivolts
 */
export template<sensor_conversion_rep Rep = i64>
[[nodiscard]] constexpr quantity<si::milli<si::volt>, Rep> to_millivolts(
  microvolts p_voltage)
{
  return detail::rescale<Rep>(
           p_voltage.numerical_value_in(p_voltage.unit), 1, 1'000) *
         si::milli<si::volt>;
}

/**
 * @brief A length in meters
 *
 * @tparam Rep - `hal::i64` (the default) rounds to whole meters; `float`
 * keeps the fraction
 * @param p_length - a reading
 * @return the length in meters
 */
export template<sensor_conversion_rep Rep = i64>
[[nodiscard]] constexpr quantity<si::metre, Rep> to_meters(micrometers p_length)
{
  return detail::rescale<Rep>(
           p_length.numerical_value_in(p_length.unit), 1, 1'000'000) *
         si::metre;
}

/**
 * @brief A length in millimeters
 *
 * @tparam Rep - `hal::i64` (the default) rounds to whole millimeters;
 * `float` keeps the fraction
 * @param p_length - a reading
 * @return the length in millimeters
 */
export template<sensor_conversion_rep Rep = i64>
[[nodiscard]] constexpr quantity<si::milli<si::metre>, Rep> to_millimeters(
  micrometers p_length)
{
  return detail::rescale<Rep>(
           p_length.numerical_value_in(p_length.unit), 1, 1'000) *
         si::milli<si::metre>;
}

/**
 * @brief An angular velocity in degrees per second
 *
 * @tparam Rep - `hal::i64` (the default) rounds to whole degrees per second;
 * `float` keeps the fraction
 * @param p_speed - a reading
 * @return the angular velocity in degrees per second
 */
export template<sensor_conversion_rep Rep = i64>
[[nodiscard]] constexpr quantity<angular::degree / si::second, Rep>
to_degrees_per_second(microdegrees_per_second p_speed)
{
  return detail::rescale<Rep>(
           p_speed.numerical_value_in(p_speed.unit), 1, 1'000'000) *
         (angular::degree / si::second);
}

/**
 * @brief An angular velocity in revolutions per minute
 *
 * One revolution per minute is 6 degrees per second.
 *
 * @tparam Rep - `hal::i64` (the default) rounds to whole rpm; `float` keeps
 * the fraction
 * @param p_speed - a reading
 * @return the angular velocity in revolutions per minute
 */
export template<sensor_conversion_rep Rep = i64>
[[nodiscard]] constexpr quantity<angular::revolution / si::minute, Rep> to_rpm(
  microdegrees_per_second p_speed)
{
  return detail::rescale<Rep>(
           p_speed.numerical_value_in(p_speed.unit), 1, 6'000'000) *
         (angular::revolution / si::minute);
}

/**
 * @brief An acceleration in standard gravity, g
 *
 * @tparam Rep - `hal::i64` (the default) rounds to whole g; `float` keeps the
 * fraction
 * @param p_acceleration - a reading
 * @return the acceleration in g
 */
export template<sensor_conversion_rep Rep = i64>
[[nodiscard]] constexpr quantity<standard_gravity, Rep> to_gravity(
  micro_gravity p_acceleration)
{
  return detail::rescale<Rep>(
           p_acceleration.numerical_value_in(p_acceleration.unit),
           1,
           1'000'000) *
         standard_gravity;
}

/**
 * @brief An acceleration in thousandths of standard gravity, mg
 *
 * @tparam Rep - `hal::i64` (the default) rounds to whole mg; `float` keeps
 * the fraction
 * @param p_acceleration - a reading
 * @return the acceleration in mg
 */
export template<sensor_conversion_rep Rep = i64>
[[nodiscard]] constexpr quantity<si::milli<standard_gravity>, Rep>
to_milli_gravity(micro_gravity p_acceleration)
{
  return detail::rescale<Rep>(
           p_acceleration.numerical_value_in(p_acceleration.unit), 1, 1'000) *
         si::milli<standard_gravity>;
}

/**
 * @brief An acceleration in meters per second squared
 *
 * One g is exactly 9.80665 m/s². The integer form holds readings up to about
 * ±9.4 × 10⁶ g, far past any accelerometer.
 *
 * @tparam Rep - `hal::i64` (the default) rounds to whole m/s²; `float` keeps
 * the fraction
 * @param p_acceleration - a reading
 * @return the acceleration in m/s²
 */
export template<sensor_conversion_rep Rep = i64>
[[nodiscard]] constexpr quantity<si::metre / square(si::second), Rep>
to_meters_per_second_squared(micro_gravity p_acceleration)
{
  // µg × 9.80665 / 10⁶ = µg × 980,665 / 10¹¹
  return detail::rescale<Rep>(
           p_acceleration.numerical_value_in(p_acceleration.unit),
           980'665,
           100'000'000'000) *
         (si::metre / square(si::second));
}

/**
 * @brief A magnetic flux density in microteslas
 *
 * @tparam Rep - `hal::i64` (the default) rounds to whole microteslas; `float`
 * keeps the fraction
 * @param p_field - a reading
 * @return the magnetic flux density in microteslas
 */
export template<sensor_conversion_rep Rep = i64>
[[nodiscard]] constexpr quantity<si::micro<si::tesla>, Rep> to_microteslas(
  nanoteslas p_field)
{
  return detail::rescale<Rep>(
           p_field.numerical_value_in(p_field.unit), 1, 1'000) *
         si::micro<si::tesla>;
}

/**
 * @brief An angle in degrees
 *
 * @tparam Rep - `hal::i64` (the default) rounds to whole degrees; `float`
 * keeps the fraction
 * @param p_angle - an angle
 * @return the angle in degrees
 */
export template<sensor_conversion_rep Rep = i64>
[[nodiscard]] constexpr quantity<angular::degree, Rep> to_degrees(
  microdegrees p_angle)
{
  return detail::rescale<Rep>(
           p_angle.numerical_value_in(p_angle.unit), 1, 1'000'000) *
         angular::degree;
}

/**
 * @brief A torque in newton meters
 *
 * @tparam Rep - `hal::i64` (the default) rounds to whole newton meters;
 * `float` keeps the fraction
 * @param p_torque - a torque
 * @return the torque in newton meters
 */
export template<sensor_conversion_rep Rep = i64>
[[nodiscard]] constexpr quantity<si::newton * si::metre, Rep> to_newton_meters(
  micronewton_meters p_torque)
{
  return detail::rescale<Rep>(
           p_torque.numerical_value_in(p_torque.unit), 1, 1'000'000) *
         (si::newton * si::metre);
}

/**
 * @brief A torque in millinewton meters
 *
 * @tparam Rep - `hal::i64` (the default) rounds to whole millinewton meters;
 * `float` keeps the fraction
 * @param p_torque - a torque
 * @return the torque in millinewton meters
 */
export template<sensor_conversion_rep Rep = i64>
[[nodiscard]] constexpr quantity<si::milli<si::newton> * si::metre, Rep>
to_millinewton_meters(micronewton_meters p_torque)
{
  return detail::rescale<Rep>(
           p_torque.numerical_value_in(p_torque.unit), 1, 1'000) *
         (si::milli<si::newton> * si::metre);
}

/**
 * @brief A pressure in pascals
 *
 * @tparam Rep - `hal::i64` (the default) rounds to whole pascals; `float`
 * keeps the fraction
 * @param p_pressure - a reading
 * @return the pressure in pascals
 */
export template<sensor_conversion_rep Rep = i64>
[[nodiscard]] constexpr quantity<si::pascal, Rep> to_pascals(
  micropascals p_pressure)
{
  return detail::rescale<Rep>(
           p_pressure.numerical_value_in(p_pressure.unit), 1, 1'000'000) *
         si::pascal;
}

/**
 * @brief A pressure in hectopascals, the unit of weather reports
 *
 * One hectopascal is 100 Pa, the same as one millibar.
 *
 * @tparam Rep - `hal::i64` (the default) rounds to whole hectopascals;
 * `float` keeps the fraction
 * @param p_pressure - a reading
 * @return the pressure in hectopascals
 */
export template<sensor_conversion_rep Rep = i64>
[[nodiscard]] constexpr quantity<si::hecto<si::pascal>, Rep> to_hectopascals(
  micropascals p_pressure)
{
  return detail::rescale<Rep>(
           p_pressure.numerical_value_in(p_pressure.unit), 1, 100'000'000) *
         si::hecto<si::pascal>;
}

/**
 * @brief A temperature in kelvin
 *
 * @tparam Rep - `hal::i64` (the default) rounds to whole kelvin; `float`
 * keeps the fraction
 * @param p_temperature - a reading
 * @return the temperature in kelvin
 */
export template<sensor_conversion_rep Rep = i64>
[[nodiscard]] constexpr quantity<si::kelvin, Rep> to_kelvin(
  nanokelvin p_temperature)
{
  return delta<si::kelvin>(detail::rescale<Rep>(
    p_temperature.numerical_value_in(p_temperature.unit), 1, 1'000'000'000));
}

/**
 * @brief A temperature in millikelvin
 *
 * @tparam Rep - `hal::i64` (the default) rounds to whole millikelvin; `float`
 * keeps the fraction
 * @param p_temperature - a reading
 * @return the temperature in millikelvin
 */
export template<sensor_conversion_rep Rep = i64>
[[nodiscard]] constexpr quantity<si::milli<si::kelvin>, Rep> to_millikelvin(
  nanokelvin p_temperature)
{
  return delta<si::milli<si::kelvin>>(detail::rescale<Rep>(
    p_temperature.numerical_value_in(p_temperature.unit), 1, 1'000'000));
}

/**
 * @brief A temperature in degrees Celsius
 *
 * Returns a point on the Celsius scale, not a difference, so converting it
 * back to kelvin adds the 273.15 K offset:
 *
 * ```cpp
 * auto const celsius = hal::to_celsius(sensor.read());
 * auto const value = celsius.quantity_from(si::ice_point)
 *                      .numerical_value_in(si::degree_Celsius);
 * ```
 *
 * @tparam Rep - `hal::i64` (the default) rounds to whole degrees; `float`
 * keeps the fraction
 * @param p_temperature - a reading
 * @return the temperature in degrees Celsius
 */
export template<sensor_conversion_rep Rep = i64>
[[nodiscard]] constexpr quantity_point<si::degree_Celsius, si::ice_point, Rep>
to_celsius(nanokelvin p_temperature)
{
  auto const from_zero = p_temperature - zero_celsius;
  return point<si::degree_Celsius>(detail::rescale<Rep>(
    from_zero.numerical_value_in(from_zero.unit), 1, 1'000'000'000));
}

/**
 * @brief A temperature in thousandths of a degree Celsius, as a plain number
 *
 * For printing a fraction of a degree without floating point math:
 *
 * ```cpp
 * // 23.4375 °C is 23,438
 * auto const temperature = hal::to_millicelsius<hal::i32>(sensor.read());
 * ```
 *
 * The result has no unit, unlike that of `hal::to_celsius()`, so don't
 * calculate with it. Use the reading for that.
 *
 * @tparam Rep - `hal::i64` (the default) and other integers round to the
 * nearest thousandth of a degree; `float` keeps the fraction. A `hal::i32` is
 * large enough for up to about ±2.1 million °C.
 * @param p_temperature - a reading
 * @return the temperature in thousandths of a degree Celsius
 */
export template<sensor_conversion_rep Rep = i64>
[[nodiscard]] constexpr Rep to_millicelsius(nanokelvin p_temperature)
{
  auto const from_zero = p_temperature - zero_celsius;
  return detail::rescale<Rep>(
    from_zero.numerical_value_in(from_zero.unit), 1, 1'000'000);
}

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
export template<class T = u16>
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
export template<std::unsigned_integral T>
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
 * value of `-full - 1`, the most negative `T`, is clamped to `-full`, so
 * `value()` is always from `-full` to `full`. Everything else matches
 * `hal::upercent`: clamping, NaN as 0%, rounding to the nearest step, no
 * implicit conversion from an integer, and a layout of exactly one `T` in the
 * processor's own byte order.
 *
 * @tparam T - the signed integer that holds it
 */
export template<std::signed_integral T>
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
   * @param p_value - `-full` for -100%, 0 for 0% and `full` for 100%. The
   * most negative `T`, `-full - 1`, becomes `-full`.
   */
  constexpr explicit spercent(T p_value) noexcept
    : m_value(std::max(p_value, static_cast<T>(-full)))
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
export using upercent8 = upercent<u8>;
/// 0% to 100% in 0 to 65,535
export using upercent16 = upercent<u16>;
/// 0% to 100% in 0 to 4,294,967,295
export using upercent32 = upercent<u32>;
/// -100% to 100% in -127 to 127
export using spercent8 = spercent<i8>;
/// -100% to 100% in -32,767 to 32,767
export using spercent16 = spercent<i16>;
/// -100% to 100% in -2,147,483,647 to 2,147,483,647
export using spercent32 = spercent<i32>;

/**
 * @brief Set of possible pin mode resistor settings.
 *
 * See each enumeration to get more details about when and how these should be
 * used.
 *
 */
export enum class pin_resistor : u8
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
