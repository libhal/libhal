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

namespace {
/// Reports the position it was last sent to
class fake_velocity_servo final : public hal::velocity_servo
{
private:
  void driver_enable(bool) override
  {
  }

  void driver_position(hal::revolutions p_target_position) override
  {
    m_position = p_target_position;
  }

  position_range_t driver_position_range() override
  {
    return { .min = -1.0f * rev, .max = 1.0f * rev };
  }

  hal::revolutions driver_position() override
  {
    return m_position;
  }

  bool driver_is_moving() override
  {
    return false;
  }

  void driver_configure(settings const&) override
  {
  }

  status_t driver_status() override
  {
    return {};
  }

  range_t driver_velocity_range() override
  {
    return {};
  }

  hal::revolutions m_position = 0.0f * rev;
};

void position_test()
{
  using namespace boost::ut;

  "position() sets and reads through feedback_servo"_test = []() {
    // Setup
    fake_velocity_servo fake;
    hal::feedback_servo& servo = fake;

    // Exercise
    servo.position(0.25f * rev);

    // Verify
    expect(that % 0.25f == servo.position().numerical_value_in(rev));
  };

  "position() sets and reads through a servo derived from feedback_servo"_test =
    []() {
      // Setup
      fake_velocity_servo fake;
      hal::velocity_servo& servo = fake;

      // Exercise
      servo.position(-0.5f * rev);

      // Verify
      expect(that % -0.5f == servo.position().numerical_value_in(rev));
    };

  "position() set through basic_servo is what feedback_servo reads"_test =
    []() {
      // Setup
      fake_velocity_servo fake;
      hal::basic_servo& commanded = fake;
      hal::feedback_servo& measured = fake;

      // Exercise
      commanded.position(0.75f * rev);

      // Verify
      expect(that % 0.75f == measured.position().numerical_value_in(rev));
    };
}
}  // namespace

int main()
{
  position_test();
}
