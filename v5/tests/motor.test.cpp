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
using mp_units::si::unit_symbols::min;
using mp_units::si::unit_symbols::s;

namespace {
/// Reports the velocity it was last sent, and throws above 600 rpm
class fake_velocity_motor final : public hal::velocity_motor
{
public:
  bool enabled = true;
  hal::microdegrees_per_second commanded_velocity{};

private:
  void driver_enable(bool p_state) override
  {
    enabled = p_state;
  }

  void driver_velocity(hal::microdegrees_per_second p_velocity) override
  {
    auto const max = driver_velocity_range().max;
    if (p_velocity > max or p_velocity < -max) {
      throw hal::operation_not_supported(this);
    }
    commanded_velocity = p_velocity;
  }

  status_t driver_status() override
  {
    return { .velocity = commanded_velocity };
  }

  range_t driver_velocity_range() override
  {
    return { .max = 600 * rev / min };
  }
};

/// The number of microdegrees per second in a velocity
hal::i64 microdegrees_per_second(hal::microdegrees_per_second p_velocity)
{
  return p_velocity.numerical_value_in(p_velocity.unit);
}

void velocity_motor_test()
{
  using namespace boost::ut;

  "velocity() reaches the driver and status() reads it back"_test = []() {
    // Setup
    fake_velocity_motor fake;
    hal::velocity_motor& motor = fake;

    // Exercise
    motor.velocity(120 * rev / min);

    // Verify
    // 120 rpm is 720 °/s
    auto const velocity = motor.status().velocity;
    expect(that % 720'000'000 == microdegrees_per_second(velocity));
    expect(that % 120 == hal::to_rpm(velocity).numerical_value_in(rev / min));
  };

  "a negative velocity keeps its sign"_test = []() {
    // Setup
    fake_velocity_motor fake;
    hal::velocity_motor& motor = fake;

    // Exercise
    motor.velocity(-90 * deg / s);

    // Verify
    expect(that % -90'000'000 ==
           microdegrees_per_second(motor.status().velocity));
  };

  "velocity() above velocity_range() throws"_test = []() {
    // Setup
    fake_velocity_motor fake;
    hal::velocity_motor& motor = fake;
    auto const max = motor.velocity_range().max;

    // Exercise + Verify
    expect(throws<hal::operation_not_supported>(
      [&motor, max]() { motor.velocity(max + (1 * deg / s)); }));
    expect(throws<hal::operation_not_supported>(
      [&motor, max]() { motor.velocity(-max - (1 * deg / s)); }));
    expect(nothrow([&motor, max]() { motor.velocity(-max); }));
  };

  "enable() reaches the driver"_test = []() {
    // Setup
    fake_velocity_motor fake;
    hal::velocity_motor& motor = fake;

    // Exercise
    motor.enable(false);

    // Verify
    expect(not fake.enabled);

    // Exercise
    motor.enable(true);

    // Verify
    expect(fake.enabled);
  };
}
}  // namespace

int main()
{
  velocity_motor_test();
}
