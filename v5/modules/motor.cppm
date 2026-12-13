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

export module hal:motor;

import :units;

export namespace hal::inline v5 {
/**
 * @brief Hardware abstraction for an open loop rotational actuator
 *
 * The motor interface can represent a variety of things such as:
 *
 *   - A driver for motor controller IC like the DRV8801
 *   - A driver for a motor with integrated controller & serial interface
 *   - A unidirectional motor controlled by a single transistor
 *   - A servo with open loop motor control
 *
 */
class motor
{
public:
  /**
   * @brief Apply power to the motor
   *
   * Power is a percentage and thus cannot be used as a way to gauge how fast
   * the motor is moving. In general applying more power means to increase speed
   * and/or torque to the motor.
   *
   * - 0% power would mean that no power is being applied to the motor. In this
   *   situation an unloaded motor will not move. 0% power does not guarantee
   *   that the motor will hold its position. These specifics depend greatly on
   *   the type of motor used and careful selection of motor and motor driver
   *   are important for applications using this interface.
   *
   * - 100% power means that the maximum available of power is being applied to
   *   the motor. As an example, if the max voltage of a DC brushed motor's
   *   power supply is 12V, then 12V would be supplied to this motor.
   *
   * - 50% power would mean that half of the available power is being applied to
   *   the motor. Using the same example, in this case 6V would be applied to
   *   the motor either as a DC constant voltage or via PWM at 50% duty cycle.
   *
   * - Negative values will cause the motor to move in the opposite
   *   direction as positive values. In the event that motor driver can *
   *   only go in one direction, this function should clamp the power applied to
   *   0%.
   *
   * ```cpp
   * motor.power(-0.5f);                       // 50% backward
   * motor.power(hal::scale{ adc, 0, 4095 });  // 0 is -100%, 4095 is 100%
   * motor.power(hal::spercent16(raw));        // already scaled
   * ```
   *
   * @param p_power - -100% to 100% power; see `hal::spercent`
   */
  void power(spercent16 p_power)
  {
    driver_power(p_power);
  }

protected:
  ~motor() = default;

private:
  virtual void driver_power(spercent16 p_power) = 0;
};
/**
 * @brief Interface for motors with closed-loop velocity control
 *
 * The motor measures its own velocity and holds the commanded velocity as the
 * load changes. Unlike `hal::velocity_servo`, it has no target position: it
 * keeps turning until told otherwise.
 *
 * Velocities are whole microdegrees per second
 * (`hal::microdegrees_per_second`). Whole numbers of a larger unit convert
 * exactly, without a cast:
 *
 * ```cpp
 * motor.velocity(120 * rev / min);    // 720,000,000 µ°/s
 * motor.velocity(-90 * deg / s);      // 90 °/s the other way
 * auto rpm = hal::to_rpm(motor.status().velocity);
 * ```
 */
class velocity_motor
{
public:
  /**
   * @brief The motor's measured state
   */
  struct status_t
  {
    microdegrees_per_second velocity;  ///< Current velocity
  };

  /**
   * @brief The velocity limits of the motor
   */
  struct range_t
  {
    microdegrees_per_second max;  ///< Maximum velocity in either direction
  };

  /**
   * @brief Enable or disable the motor
   *
   * When disabled, the motor stops applying power and coasts. It may enter a
   * low-power braking mode, but does not control its velocity.
   *
   * Calling this is not required to control the motor. A motor must be usable
   * directly after construction, so calling `enable(true)` after construction
   * does nothing. `enable(true)` is only needed to re-enable a motor after
   * `enable(false)` was called.
   *
   * @param p_state - true to enable, false to disable
   */
  void enable(bool p_state)
  {
    driver_enable(p_state);
  }

  /**
   * @brief Turn the motor at a velocity
   *
   * The sign sets the direction. Which way a positive velocity turns depends
   * on how the motor is mounted, so the interface doesn't define it.
   *
   * A velocity beyond `velocity_range().max`, in either direction, saturates
   * at it. When motors must keep a ratio, such as the two sides of a
   * differential drive, scale all of their velocities to fit the range before
   * calling this. If only one motor saturates, the ratio changes, and the
   * robot turns differently than asked.
   *
   * @param p_velocity - Target velocity
   */
  void velocity(microdegrees_per_second p_velocity)
  {
    driver_velocity(p_velocity);
  }

  /**
   * @brief Get the motor's measured state
   *
   * @return status_t - the measured velocity
   */
  [[nodiscard]] status_t status()
  {
    return driver_status();
  }

  /**
   * @brief Get the velocity limits of the motor
   *
   * @return range_t - the largest velocity, in either direction. Larger
   * commands saturate at it.
   */
  [[nodiscard]] range_t velocity_range()
  {
    return driver_velocity_range();
  }

protected:
  ~velocity_motor() = default;

private:
  virtual void driver_enable(bool p_state) = 0;
  virtual void driver_velocity(microdegrees_per_second p_velocity) = 0;
  virtual status_t driver_status() = 0;
  virtual range_t driver_velocity_range() = 0;
};
}  // namespace hal::inline v5
