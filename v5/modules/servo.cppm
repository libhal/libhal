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

export module hal:servo;

import :units;

namespace hal::inline v5 {
/**
 * @brief Interface for the most basic of servos, devices that can be instructed
 * to move to a specific location and hold their position.
 *
 * This interface represents simple positional servos without feedback
 * capabilities. Basic servos are typically controlled via PWM signals with
 * position determined by pulse width.
 *
 * Positions are whole microdegrees in an i64 (`hal::microdegrees`), velocities
 * whole microdegrees per second (`hal::microdegrees_per_second`) and torques
 * whole micronewton meters (`hal::micronewton_meters`). Whole numbers of a
 * larger unit convert exactly, without a cast:
 *
 * ```cpp
 * servo.position(90 * deg);                         // 90,000,000 µ°
 * velocity_servo.configure({ .velocity = 120 * rev / min });
 * ```
 *
 * `hal::to_degrees()`, `hal::to_rpm()` and `hal::to_newton_meters()` convert
 * them back for display.
 */
export class basic_servo
{
public:
  /**
   * @brief Structure defining the minimum and maximum position range of the
   * servo
   */
  struct position_range_t
  {
    microdegrees min;  ///< Minimum position
    microdegrees max;  ///< Maximum position
  };

  /**
   * @brief Enable or disable the servo
   *
   * When disabled, the servo will go limp as if power was removed. The servo
   * may enter a low-power braking mode, but should not actively control
   * position.
   *
   * Calling this is not required to control the servo. A servo must be usable
   * directly after construction, so calling `enable(true)` after construction
   * does nothing. `enable(true)` is only needed to re-enable a servo after
   * `enable(false)` was called.
   *
   * @param p_state - true to enable, false to disable
   */
  void enable(bool p_state)
  {
    driver_enable(p_state);
  }

  /**
   * @brief Set the target position for the servo
   *
   * Moves the servo to the specified position and holds it there.
   * Position must be within the range returned by position_range().
   *
   * @param p_target_position - The position to move to
   */
  void position(microdegrees p_target_position)
  {
    driver_position(p_target_position);
  }

  /**
   * @brief Get the valid position range for this servo
   *
   * @return position_range_t - The minimum and maximum position
   */
  [[nodiscard]] position_range_t position_range()
  {
    return driver_position_range();
  }

protected:
  ~basic_servo() = default;

private:
  virtual void driver_enable(bool p_state) = 0;
  virtual void driver_position(microdegrees p_target_position) = 0;
  virtual position_range_t driver_position_range() = 0;
};

/**
 * @brief Interface for servos with position feedback capabilities
 *
 * This interface extends basic_servo to add methods for reading the current
 * position and determining if the servo is in motion.
 */
export class feedback_servo : public basic_servo
{
public:
  /// Command a target position. Without this declaration, the `position()`
  /// below would hide it.
  using basic_servo::position;

  /**
   * @brief Get the current position of the servo
   *
   * @return microdegrees - The current position
   */
  [[nodiscard]] microdegrees position()
  {
    return driver_position();
  }

  /**
   * @brief Check if the servo is currently moving
   *
   * @return bool - true if the servo is in motion, false if
   * stationary
   */
  [[nodiscard]] bool is_moving()
  {
    return driver_is_moving();
  }

private:
  /// Declared again so the getter below doesn't hide it. It is the same
  /// virtual function as `basic_servo`'s.
  void driver_position(microdegrees p_target_position) override = 0;
  virtual microdegrees driver_position() = 0;
  virtual bool driver_is_moving() = 0;
};

/**
 * @brief Interface for servos with variable velocity control
 *
 * Allows for controlling the speed at which the servo moves to position
 * targets. If hardware supports torque control, implementations should accept a
 * max_torque parameter in their constructor to bound the applied torque.
 */
export class velocity_servo : public feedback_servo
{
public:
  /**
   * @brief Settings structure for configuring velocity parameters
   */
  struct settings
  {
    microdegrees_per_second velocity;  ///< Target velocity
  };

  /**
   * @brief Structure containing current velocity status
   */
  struct status_t
  {
    microdegrees_per_second velocity;  ///< Current velocity
  };

  /**
   * @brief Structure defining velocity limits
   */
  struct range_t
  {
    microdegrees_per_second max;  ///< Maximum velocity; larger ones saturate
  };

  /**
   * @brief Configure the velocity parameters for the servo
   *
   * Sets the velocity that will be used for subsequent position commands. A
   * velocity beyond `velocity_range().max`, in either direction, saturates at
   * it.
   *
   * When servos must keep a ratio, such as the joints of an arm that should
   * arrive together, scale all of their velocities to fit the range before
   * calling this. If only one servo saturates, the ratio changes, and that
   * servo arrives late.
   *
   * @param p_settings - Structure containing velocity parameters
   */
  void configure(settings const& p_settings)
  {
    driver_configure(p_settings);
  }

  /**
   * @brief Get the current velocity status
   *
   * @return status_t - Structure containing current velocity
   * information
   */
  [[nodiscard]] status_t status()
  {
    return driver_status();
  }

  /**
   * @brief Get the valid velocity range for this servo
   *
   * @return range_t - The minimum and maximum velocities
   */
  [[nodiscard]] range_t velocity_range()
  {
    return driver_velocity_range();
  }

private:
  virtual void driver_configure(settings const& p_settings) = 0;
  virtual status_t driver_status() = 0;
  virtual range_t driver_velocity_range() = 0;
};

/**
 * @brief Interface for servos with variable torque control
 *
 * Allows for controlling the torque applied during position movements.
 * Implementations should accept a constant speed value during construction
 * if the hardware supports velocity control.
 */
export class torque_servo : public feedback_servo
{
public:
  /**
   * @brief Settings structure for configuring torque parameters
   */
  struct settings
  {
    micronewton_meters torque;  ///< Target torque
  };

  /**
   * @brief Structure containing current torque status
   */
  struct status_t
  {
    micronewton_meters torque;  ///< Current torque
  };

  /**
   * @brief Structure defining torque limits
   */
  struct range_t
  {
    micronewton_meters max;  ///< Maximum torque
  };

  /**
   * @brief Configure the torque parameters for the servo
   *
   * Sets the torque limit that will be applied during position commands.
   *
   * @param p_settings - Structure containing torque parameters
   * @throws hal::operation_not_supported - if the settings cannot be
   * accommodated by the servo. This occurs if the magnitude of the value is
   * greater than the value returned from range().
   */
  void configure(settings const& p_settings)
  {
    driver_configure(p_settings);
  }

  /**
   * @brief Get the current torque status
   *
   * @return status_t - Structure containing current torque
   * information
   */
  [[nodiscard]] status_t status()
  {
    return driver_status();
  }

  /**
   * @brief Get the valid torque range for this servo
   *
   * @return range_t - The minimum and maximum torque values
   */
  [[nodiscard]] range_t torque_range()
  {
    return driver_torque_range();
  }

private:
  virtual void driver_configure(settings const& p_settings) = 0;
  virtual status_t driver_status() = 0;
  virtual range_t driver_torque_range() = 0;
};

/**
 * @brief Interface for servos with both variable velocity and torque control
 *
 * Allows for simultaneous control of both velocity and torque parameters
 * for advanced servo applications.
 */
export class veltor_servo : public feedback_servo
{
public:
  /**
   * @brief Combined range structure for velocity and torque
   */
  struct range_t
  {
    velocity_servo::range_t velocity;  ///< Velocity range
    torque_servo::range_t torque;      ///< Torque range
  };

  /**
   * @brief Settings structure for configuring velocity and torque
   */
  struct settings
  {
    micronewton_meters torque;         ///< Target torque
    microdegrees_per_second velocity;  ///< Target velocity
  };

  /**
   * @brief Structure containing current velocity and torque status
   */
  struct status_t
  {
    micronewton_meters torque;         ///< Current torque
    microdegrees_per_second velocity;  ///< Current velocity
  };

  /**
   * @brief Configure velocity and torque parameters
   *
   * Sets both velocity and torque values to be used for subsequent
   * position commands. Only the magnitude (absolute values) of the values are
   * taken.
   *
   * @param p_settings - Structure containing velocity and torque parameters
   * @throws hal::operation_not_supported - if the settings cannot be
   * accommodated by the servo. This occurs if the magnitude of the value is
   * greater than the value returned from range().
   */
  void configure(settings const& p_settings)
  {
    driver_configure(p_settings);
  }

  /**
   * @brief Set the target velocity
   *
   * Directly sets just the velocity parameter while maintaining other settings.
   *
   * @param p_target_velocity - Target velocity
   */
  void velocity(microdegrees_per_second p_target_velocity)
  {
    driver_velocity(p_target_velocity);
  }

  /**
   * @brief Get current velocity and torque status
   *
   * @return status_t - Structure containing current velocity
   * and torque information
   */
  [[nodiscard]] status_t status()
  {
    return driver_status();
  }

  /**
   * @brief Get the valid ranges for velocity and torque
   *
   * @return range_t - Structure containing velocity and torque
   * range information
   */
  [[nodiscard]] range_t range()
  {
    return driver_range();
  }

private:
  virtual void driver_configure(settings const& p_settings) = 0;
  virtual void driver_velocity(microdegrees_per_second p_target_velocity) = 0;
  virtual status_t driver_status() = 0;
  virtual range_t driver_range() = 0;
};
}  // namespace hal::inline v5
