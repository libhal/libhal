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

#include <boost/ut.hpp>

import hal;

using namespace mp_units::angular::unit_symbols;
using mp_units::si::unit_symbols::m;
using mp_units::si::unit_symbols::min;
using mp_units::si::unit_symbols::mN;
using mp_units::si::unit_symbols::N;

namespace {
/// Reports the position and velocity it was last sent
class fake_velocity_servo final : public hal::velocity_servo
{
public:
  hal::microdegrees_per_second configured_velocity{};

private:
  void driver_enable(bool) override
  {
  }

  void driver_position(hal::microdegrees p_target_position) override
  {
    m_position = p_target_position;
  }

  position_range_t driver_position_range() override
  {
    return { .min = -360 * deg, .max = 360 * deg };
  }

  hal::microdegrees driver_position() override
  {
    return m_position;
  }

  bool driver_is_moving() override
  {
    return false;
  }

  void driver_configure(settings const& p_settings) override
  {
    configured_velocity = p_settings.velocity;
  }

  status_t driver_status() override
  {
    return { .velocity = configured_velocity };
  }

  range_t driver_velocity_range() override
  {
    return {};
  }

  hal::microdegrees m_position{};
};

/// The number of microdegrees in an angle
hal::i64 microdegrees(hal::microdegrees p_angle)
{
  return p_angle.numerical_value_in(p_angle.unit);
}

void position_test()
{
  using namespace boost::ut;

  "position() sets and reads through feedback_servo"_test = []() {
    // Setup
    fake_velocity_servo fake;
    hal::feedback_servo& servo = fake;

    // Exercise
    servo.position(90 * deg);

    // Verify
    expect(that % 90'000'000 == microdegrees(servo.position()));
  };

  "position() sets and reads through a servo derived from feedback_servo"_test =
    []() {
      // Setup
      fake_velocity_servo fake;
      hal::velocity_servo& servo = fake;

      // Exercise
      servo.position(-180 * deg);

      // Verify
      expect(that % -180'000'000 == microdegrees(servo.position()));
    };

  "position() set through basic_servo is what feedback_servo reads"_test =
    []() {
      // Setup
      fake_velocity_servo fake;
      hal::basic_servo& commanded = fake;
      hal::feedback_servo& measured = fake;

      // Exercise
      commanded.position(270 * deg);

      // Verify
      expect(that % 270'000'000 == microdegrees(measured.position()));
    };
}

void units_test()
{
  using namespace boost::ut;

  "whole degrees, millidegrees and turns convert exactly"_test = []() {
    // Setup
    fake_velocity_servo fake;
    hal::basic_servo& servo = fake;

    // Exercise + Verify
    servo.position(45'500 * mp_units::si::milli<mp_units::angular::degree>);
    expect(that % 45'500'000 == microdegrees(fake.position()));
    servo.position(2 * rev);
    expect(that % 720'000'000 == microdegrees(fake.position()));
  };

  "whole rpm converts exactly to microdegrees per second"_test = []() {
    // Setup
    fake_velocity_servo fake;
    hal::velocity_servo& servo = fake;

    // Exercise
    servo.configure({ .velocity = 120 * rev / min });

    // Verify
    // 120 rpm is 720 °/s
    auto const velocity = servo.status().velocity;
    expect(that % 720'000'000 == velocity.numerical_value_in(velocity.unit));
    expect(that % 120 == hal::to_rpm(velocity).numerical_value_in(rev / min));
  };

  "to_degrees() and the torque helpers round to whole units"_test = []() {
    // Setup
    hal::microdegrees const angle =
      90'499'999 * mp_units::si::micro<mp_units::angular::degree>;
    hal::micronewton_meters const torque{ -1'500'000,
                                          hal::micronewton_meters::unit };

    // Exercise + Verify
    expect(that % 90 == hal::to_degrees(angle).numerical_value_in(deg));
    expect(that % -2 ==
           hal::to_newton_meters(torque).numerical_value_in(N * m));
    expect(that % -1'500 ==
           hal::to_millinewton_meters(torque).numerical_value_in(mN * m));
    expect(that % -1.5f ==
           hal::to_newton_meters<float>(torque).numerical_value_in(N * m));
  };
}
}  // namespace

int main()
{
  position_test();
  units_test();
}
