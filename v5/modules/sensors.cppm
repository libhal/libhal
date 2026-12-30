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

export module hal:sensors;

import :units;

namespace hal::inline v5 {
/**
 * @brief current sensor hardware abstraction interface
 *
 * Readings are whole microamperes in an i64: up to about ±9.2 × 10¹²
 * amperes, in 1 µA steps. Products and running totals of readings don't
 * overflow in practice. `hal::to_amperes()` and `hal::to_milliamperes()`
 * convert a reading for display, as an integer or, with `<float>`, with its
 * fraction.
 *
 * ```cpp
 * auto const current = sensor.read();
 * auto const power = current * voltage.read();  // pW, exact up to 9.2 MW
 * auto const milliamps = hal::to_milliamperes(current);
 * auto const amps = hal::to_amperes<float>(current);
 * ```
 *
 * Dividing an i64 by a value known only at run time is slow on 32-bit
 * microcontrollers, over 1,000 cycles on a Cortex-M3 for a large value.
 * Divide by constants, multiply by an inverse, or narrow to i32 first.
 */
export class current_sensor
{
public:
  /**
   * @brief Reads the most up to date current from the sensor
   *
   * @return microamperes - the current, rounded to the nearest microampere
   */
  [[nodiscard]] microamperes read()
  {
    return driver_read();
  }

protected:
  ~current_sensor() = default;

private:
  virtual microamperes driver_read() = 0;
};

/**
 * @brief A voltage sensor hardware abstraction interface
 *
 * Readings are whole microvolts in an i64: up to about ±9.2 × 10¹² volts,
 * in 1 µV steps. `hal::to_volts()` and `hal::to_millivolts()` convert a reading
 * for display. See `hal::current_sensor` for why to avoid dividing readings by
 * run-time values.
 */
export class volt_sensor
{
public:
  /**
   * @brief Reads the most up to date voltage measured from the sensor
   *
   * @return microvolts - the voltage, rounded to the nearest microvolt
   */
  [[nodiscard]] microvolts read()
  {
    return driver_read();
  }

protected:
  ~volt_sensor() = default;

private:
  virtual microvolts driver_read() = 0;
};

/**
 * @brief Linear distance hardware abstraction interface
 *
 * A distance sensor reports either the distance to an object or how far
 * something has moved along a line. Examples of distance sensors are:
 *
 *    - Linear Potentiometers
 *    - LIDAR or TOF (time of flight) sensors
 *    - Ultrasonic range finders
 *    - Infrared Distance Sensors
 *    - Linear Quadrature Encoders
 *    - Linear Incremental Encoders
 *    - Linear Absolute Encoders
 *    - Linear Magnetic Encoders
 *
 * Distance sensors can be relative or absolute. A relative sensor only sees
 * movement since measurement started, so it reads 0 at application start. An
 * absolute sensor knows its position, or the distance to its target, as soon
 * as it is read.
 *
 * Examples of relative distance sensors are:
 *
 *    - Linear Quadrature Encoders
 *    - Linear Incremental Encoders
 *
 * Examples of absolute distance sensors are:
 *
 *    - Linear Potentiometers
 *    - Linear Absolute Encoders
 *    - LIDAR, TOF, ultrasonic and infrared range finders
 *
 * Distance sensors can also be finite or infinite. A finite sensor reports
 * within a fixed range, such as a potentiometer's travel or a range finder's
 * maximum distance. An infinite sensor keeps adding to its reading for as long
 * as the thing it measures moves, such as an encoder on a conveyor belt. Its
 * reading is signed and never wraps: micrometers in an i64 reach about 9.2
 * billion kilometers, so a lifetime of travel fits.
 *
 * Examples of finite distance sensors are:
 *
 *    - Linear Potentiometers
 *    - Linear Absolute Encoders
 *    - LIDAR, TOF, ultrasonic and infrared range finders
 *
 * Examples of infinite distance sensors are:
 *
 *    - Linear Quadrature Encoders
 *    - Linear Incremental Encoders
 *    - Linear Magnetic Encoders
 *
 * This interface does not report these attributes, because choosing a sensor
 * is an application architecture decision. Drivers that implement this
 * interface should document what kind of distance sensor they are, so a
 * developer can judge whether one fits their application. Software should not
 * be expected to check at run time whether it was given the right kind of
 * sensor.
 */
export class distance_sensor
{
public:
  /**
   * @brief Read the current distance measured by the device
   *
   * Readings are whole micrometers in an i64: up to about ±9.2 × 10¹²
   * meters, in 1 µm steps. `hal::to_meters()` and `hal::to_millimeters()`
   * convert a reading for display.
   *
   * @return micrometers - the distance, rounded to the nearest micrometer
   */
  [[nodiscard]] micrometers read()
  {
    return driver_read();
  }

protected:
  ~distance_sensor() = default;

private:
  virtual micrometers driver_read() = 0;
};

/**
 * @brief angular velocity sensor hardware abstraction interface
 *
 * Readings are whole microdegrees per second in an i64. Gyroscope and motor
 * datasheets use degrees per second. The range is far past any motor or
 * gyroscope. `hal::to_degrees_per_second()` and `hal::to_rpm()` convert a
 * reading for display.
 */
export class angular_velocity_sensor
{
public:
  /**
   * @brief Reads the most up to date angular velocity from the sensor
   *
   * @return microdegrees_per_second - the angular velocity, rounded to the
   * nearest microdegree per second
   */
  [[nodiscard]] microdegrees_per_second read()
  {
    return driver_read();
  }

protected:
  ~angular_velocity_sensor() = default;

private:
  virtual microdegrees_per_second driver_read() = 0;
};

/**
 * @brief How many counts of a rotation sensor make how many turns
 *
 * A ratio, so every sensor's scale is exact, including ranges that aren't a
 * whole number of counts per turn:
 *
 * - A 1,000-line quadrature encoder, counting every edge: 4,000 counts in 1
 *   turn, `{ .counts = 4'000, .revolutions = 1 }`.
 * - A 14-bit absolute magnetic encoder: `{ .counts = 16'384, .revolutions = 1
 * }`.
 * - A 12-bit potentiometer that turns 270 degrees: 4,096 counts in 3/4 of a
 *   turn, `{ .counts = 16'384, .revolutions = 3 }`.
 *
 * Both are at least 1 in any scale a sensor returns.
 */
export struct rotation_scale
{
  /// The number of counts in `revolutions` turns
  u32 counts;
  /// The number of turns that `counts` counts make
  u32 revolutions;
};

/**
 * @brief Rotation measuring hardware abstraction interface
 *
 * A rotation sensor reports its position as a count, and its scale as how
 * many counts make how many turns. Counts are exact and keep all of the
 * sensor's resolution, however far it turns. `hal::to_microdegrees()` converts
 * a count to an angle, and `hal::to_revolutions()` converts it to turns.
 *
 * Examples of rotary encoder are:
 *
 *    - Rotary Potentiometers
 *    - Quadrature Encoders
 *    - Incremental Encoders
 *    - Absolute Encoders
 *    - Rotary Magnetic Encoders
 *    - Inertial Measurement Unit or IMU
 *
 * Rotation sensors can be relative or absolute. Relative position means that
 * the sensor can only see changes in rotation from where measurement started.
 * In other words, at application start, relative encoders will start at 0.
 * Absolute encoders know their position at all times. At application start, the
 * absolute encoder will be able to determine its exact orientation relative to
 * a frame of reference when read.
 *
 * Examples of relative rotation sensors are:
 *
 *    - Quadrature Encoders
 *    - Incremental Encoders
 *
 * Examples of absolute rotation sensors are:
 *
 *    - Rotary Potentiometers
 *    - Absolute Encoders
 *    - Rotary Magnetic Encoders
 *    - IMUs
 *
 * Rotation sensors can also be finite or infinite. Finite meaning that the
 * angle that can be reported is a fixed amount for the device. Infinite means
 * that the encoder can continue rotating and adding more to its angle reading
 * forever. Infinite rotation sensors tend to not have a physical stop that
 * limits how much they can be rotated. A finite sensor's count stays within
 * its range, such as 0 to 4,095 for a 12-bit potentiometer; an infinite
 * sensor's count is signed and never wraps.
 *
 * Examples of finite rotation sensors are:
 *
 *    - Rotary Potentiometers
 *    - Absolute Encoders
 *    - IMUs
 *
 * Examples of infinite rotation sensors are:
 *
 *    - Rotary Magnetic Encoders
 *    - Quadrature Encoders
 *    - Incremental Encoders
 *
 * This interface does not provide a means to determine these attributes of a
 * rotation sensor as this is an application architecture decision. Drivers that
 * implement this interface should document what kind of rotary sensor it is
 * such that a developer can determine its applicability to their application.
 * The context of which sensor ought to be used for an application is solely
 * known at architecture definition time and software should not be expected to
 * at runtime, if the right type of rotation sensor was passed into the object.
 */
export class rotation_sensor
{
public:
  /**
   * @brief Read the current position, in counts
   *
   * @return i64 - counts from the sensor's zero. `scale()` says how many make
   * how many turns.
   */
  [[nodiscard]] i64 read()
  {
    return driver_read();
  }

  /**
   * @brief How many counts make how many turns
   *
   * Never changes for the life of the sensor, so callers can read it once and
   * keep it.
   *
   * @return rotation_scale - the sensor's scale
   */
  [[nodiscard]] rotation_scale scale()
  {
    return driver_scale();
  }

protected:
  ~rotation_sensor() = default;

private:
  virtual i64 driver_read() = 0;
  virtual rotation_scale driver_scale() = 0;
};

/**
 * @brief Convert a rotation sensor's count to an angle
 *
 * The angle includes every full turn: 2.5 turns are 900 degrees. It rounds to
 * the nearest microdegree. `hal::servo::position()` takes the same type, so a
 * servo can follow a knob:
 *
 * ```cpp
 * auto const scale = knob.scale();
 * servo.position(hal::to_microdegrees(knob.read(), scale));
 * ```
 *
 * @param p_position - a count from `hal::rotation_sensor::read()`
 * @param p_scale - the sensor's `hal::rotation_sensor::scale()`
 * @return microdegrees - the angle from the sensor's zero
 */
export [[nodiscard]] constexpr microdegrees to_microdegrees(
  i64 p_position,
  rotation_scale p_scale)
{
  i64 const counts = p_scale.counts;
  i64 const scale_angle = i64{ 360'000'000 } * p_scale.revolutions;

  // Multiplying the whole position by the angle would overflow long before the
  // result does. Only the counts that are left over need to be rounded.
  i64 const whole = (p_position / counts) * scale_angle;
  i64 const rest =
    detail::rescale<i64>(p_position % counts, scale_angle, counts);

  return (whole + rest) * si::micro<angular::degree>;
}

/**
 * @brief Convert a rotation sensor's count to revolutions
 *
 * Use `hal::to_microdegrees()` for an angle that keeps the part of a turn as an
 * integer.
 *
 * @tparam Rep - `hal::i64` (the default) rounds to whole revolutions; `float`
 * keeps the fraction, but it has 24 bits, so it loses single counts past
 * 16,777,216 counts
 * @param p_position - a count from `hal::rotation_sensor::read()`
 * @param p_scale - the sensor's `hal::rotation_sensor::scale()`
 * @return the position in revolutions
 */
export template<sensor_conversion_rep Rep = i64>
[[nodiscard]] constexpr quantity<angular::revolution, Rep> to_revolutions(
  i64 p_position,
  rotation_scale p_scale)
{
  if constexpr (std::floating_point<Rep>) {
    // Multiplying first keeps results such as 2.5 turns exact
    auto const turns =
      (static_cast<Rep>(p_position) * static_cast<Rep>(p_scale.revolutions)) /
      static_cast<Rep>(p_scale.counts);
    return turns * angular::revolution;
  } else {
    return detail::rescale<Rep>(
             p_position, p_scale.revolutions, p_scale.counts) *
           angular::revolution;
  }
}

/**
 * @brief Acceleration sensing hardware abstraction interface.
 *
 * Each axis is a whole number of millionths of standard gravity (µg) in an
 * i64. Accelerometer datasheets use g and mg. `hal::to_gravity()`,
 * `hal::to_milli_gravity()` and `hal::to_meters_per_second_squared()` convert
 * an axis for display.
 */
export class accelerometer
{
public:
  /**
   * @brief Result from reading the accelerometer.
   *
   */
  struct read_t
  {
    /**
     * @brief Acceleration in the X axis, relative to the device's reference
     * frame.
     *
     */
    micro_gravity x;
    /**
     * @brief Acceleration in the Y axis, relative to the device's reference
     * frame.
     *
     */
    micro_gravity y;
    /**
     * @brief Acceleration in the Z axis, relative to the device's reference
     * frame.
     *
     */
    micro_gravity z;
  };

  /**
   * @brief Read the latest acceleration sensed by the device
   *
   * @return read_t - measured acceleration data
   */
  [[nodiscard]] read_t read()
  {
    return driver_read();
  }

protected:
  ~accelerometer() = default;

private:
  virtual read_t driver_read() = 0;
};

/**
 * @brief Magnetic field strength sensing hardware abstraction interface.
 *
 * Magnetometers are usually used for determining the strength of a magnetic
 * field, or calculating compass headings. If the device that the magnetometer
 * is mounted on, tends to move, or change its own orientation, then it is
 * helpful to use an accelerometer or tilt sensor in order to determine
 * appropriate heading for compass calculations.
 *
 * Each axis is a whole number of nanoteslas in an i64. One gauss is 100,000
 * nT. `hal::to_microteslas()` converts an axis for display.
 */
export class magnetometer
{
public:
  /**
   * @brief Result from reading the magnetometer.
   *
   */
  struct read_t
  {
    /**
     * @brief Magnetic field strength in the X axis, relative to the device's
     * reference frame.
     *
     */
    nanoteslas x;

    /**
     * @brief Magnetic field strength in the Y axis, relative to the device's
     * reference frame.
     *
     */
    nanoteslas y;

    /**
     * @brief Magnetic field strength in the Z axis, relative to the device's
     * reference frame.
     *
     */
    nanoteslas z;
  };

  /**
   * @brief Read the latest magnetic field strength sensed by the device
   *
   * @return read_t - measured magnetic field strength on each axis, in
   * nanoteslas
   */
  [[nodiscard]] read_t read()
  {
    return driver_read();
  }

protected:
  ~magnetometer() = default;

private:
  virtual read_t driver_read() = 0;
};

/**
 * @brief Angular velocity sensing hardware abstraction interface.
 *
 * Each axis is a whole number of microdegrees per second in an i64. Gyroscope
 * datasheets use degrees per second. `hal::to_degrees_per_second()` and
 * `hal::to_rpm()` convert an axis for display.
 */
export class gyroscope
{
public:
  /**
   * @brief Result from reading the gyroscope.
   *
   */
  struct read_t
  {
    /**
     * @brief Angular velocity in the X axis, relative to the device's reference
     * frame
     */
    microdegrees_per_second x;
    /**
     * @brief Angular velocity in the Y axis, relative to the device's reference
     * frame.
     *
     */
    microdegrees_per_second y;
    /**
     * @brief Angular velocity in the Z axis, relative to the device's reference
     * frame.
     *
     */
    microdegrees_per_second z;
  };

  /**
   * @brief Read the latest angular velocity sensed by the device
   *
   * @return read_t - measured angular velocity on each axis, in
   * microdegrees per second
   */
  [[nodiscard]] read_t read()
  {
    return driver_read();
  }

protected:
  ~gyroscope() = default;

private:
  virtual read_t driver_read() = 0;
};

/**
 * @brief A temperature sensor hardware abstraction interface
 *
 * Readings are whole nanokelvin in an i64, counted from absolute zero, in
 * 1 nK steps. 0 °C is exactly 273,150,000,000 nK, so a driver converts from
 * Celsius with one integer add. Sensors with 1/16 °C or 1/128 °C steps
 * convert exactly: one step is 62,500,000 nK or 7,812,500 nK.
 * `hal::to_kelvin()`, `hal::to_millikelvin()` and `hal::to_celsius()` convert a
 * reading for display. See `hal::current_sensor` for why to avoid dividing
 * readings by run-time values.
 */
export class temperature_sensor
{
public:
  /**
   * @brief Read the current temperature measured by the device
   *
   * @return nanokelvin - the temperature, rounded to the nearest nanokelvin
   */
  [[nodiscard]] nanokelvin read()
  {
    return driver_read();
  }

protected:
  ~temperature_sensor() = default;

private:
  virtual nanokelvin driver_read() = 0;
};

/**
 * @brief An absolute pressure sensor hardware abstraction interface
 *
 * Every reading is absolute pressure, measured from a vacuum. So code that
 * takes a `pressure_sensor`, such as an altitude calculation, works with any of
 * them. These sensors measure something else and must not implement this
 * interface:
 *
 *    - Gauge sensors, which measure from the air around them
 *    - Differential sensors, which measure between two ports
 *    - Pirani and ionization vacuum gauges, whose readings depend on the gas
 *
 * Readings are whole micropascals in an i64: up to about ±9.2 × 10¹² pascals,
 * in 1 µPa steps. Air at sea level is about 101,325,000,000 µPa. A sensor's
 * offset error can make a reading near a vacuum slightly negative.
 * `hal::to_pascals()` and `hal::to_hectopascals()` convert a reading for
 * display. See `hal::current_sensor` for why to avoid dividing readings by
 * run-time values.
 */
export class pressure_sensor
{
public:
  /**
   * @brief Read the current pressure measured by the device
   *
   * This may wait for the device to finish a measurement. On common parts that
   * takes from under a millisecond to about half a second. Each driver
   * documents its longest wait.
   *
   * @return micropascals - the pressure, rounded to the nearest micropascal
   */
  [[nodiscard]] micropascals read()
  {
    return driver_read();
  }

protected:
  ~pressure_sensor() = default;

private:
  virtual micropascals driver_read() = 0;
};
}  // namespace hal::inline v5
