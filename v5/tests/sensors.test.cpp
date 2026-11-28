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

import std;
import hal;

using namespace mp_units;
using namespace mp_units::si::unit_symbols;
using angular::unit_symbols::rev;

namespace {

// =============================================================================
// current_sensor
// =============================================================================

class test_current_sensor : public hal::current_sensor
{
public:
  hal::amperes returned_value = 1.5f * A;

private:
  hal::amperes driver_read() override
  {
    return returned_value;
  }
};

void current_sensor_test() noexcept
{
  using namespace boost::ut;

  "current_sensor::read() returns value from driver"_test = [&]() {
    // Setup
    test_current_sensor test;
    test.returned_value = 2.5f * A;

    // Exercise
    auto result = test.read();

    // Verify
    expect((2.5f * A) == result);
  };
}

// =============================================================================
// volt_sensor
// =============================================================================

class test_volt_sensor : public hal::volt_sensor
{
public:
  hal::volts returned_value = 3.3f * V;

private:
  hal::volts driver_read() override
  {
    return returned_value;
  }
};

void volt_sensor_test() noexcept
{
  using namespace boost::ut;

  "volt_sensor::read() returns value from driver"_test = [&]() {
    // Setup
    test_volt_sensor test;
    test.returned_value = 5.0f * V;

    // Exercise
    auto result = test.read();

    // Verify
    expect((5.0f * V) == result);
  };
}

// =============================================================================
// distance_sensor
// =============================================================================

class test_distance_sensor : public hal::distance_sensor
{
public:
  hal::meters returned_value = 1.0f * m;

private:
  hal::meters driver_read() override
  {
    return returned_value;
  }
};

void distance_sensor_test() noexcept
{
  using namespace boost::ut;

  "distance_sensor::read() returns value from driver"_test = [&]() {
    // Setup
    test_distance_sensor test;
    test.returned_value = 0.5f * m;

    // Exercise
    auto result = test.read();

    // Verify
    expect((0.5f * m) == result);
  };
}

// =============================================================================
// angular_velocity_sensor
// =============================================================================

class test_angular_velocity_sensor : public hal::angular_velocity_sensor
{
public:
  hal::angular_velocity returned_value = 90.0f * (rev / s);
  // hal::angular_velocity returned_value = hal::angular_velocity(90.0f);

private:
  hal::angular_velocity driver_read() override
  {
    return returned_value;
  }
};

void angular_velocity_sensor_test() noexcept
{
  using namespace boost::ut;

  "angular_velocity_sensor::read() returns value from driver"_test = [&]() {
    // Setup
    test_angular_velocity_sensor test;
    test.returned_value = 180.0f * (angular::unit_symbols::rev / s);

    // Exercise
    auto result = test.read();

    // Verify
    expect((180.0f * (angular::unit_symbols::rev / s)) == result);
  };
}

// =============================================================================
// rotation_sensor
// =============================================================================

class test_rotation_sensor : public hal::rotation_sensor
{
public:
  hal::i64 returned_value = 0;
  hal::rotation_scale returned_scale{ .counts = 4'000, .revolutions = 1 };

private:
  hal::i64 driver_read() override
  {
    return returned_value;
  }

  hal::rotation_scale driver_scale() override
  {
    return returned_scale;
  }
};

void rotation_sensor_test() noexcept
{
  using namespace boost::ut;

  "rotation_sensor::read() returns value from driver"_test = [&]() {
    // Setup
    test_rotation_sensor test;
    test.returned_value = -123'456'789'012;

    // Exercise
    auto const result = test.read();

    // Verify
    expect(that % -123'456'789'012 == result);
  };

  "rotation_sensor::scale() returns scale from driver"_test = [&]() {
    // Setup
    test_rotation_sensor test;
    test.returned_scale = { .counts = 16'384, .revolutions = 3 };

    // Exercise
    auto const result = test.scale();

    // Verify
    expect(that % 16'384 == result.counts);
    expect(that % 3 == result.revolutions);
  };

  "to_revolutions() converts counts with the scale"_test = [&]() {
    // Setup
    constexpr hal::rotation_scale encoder{ .counts = 4'000, .revolutions = 1 };
    constexpr hal::rotation_scale potentiometer{ .counts = 16'384,
                                                 .revolutions = 3 };

    // Exercise + Verify
    expect((2.5f * rev) == hal::to_revolutions(10'000, encoder));
    expect((-0.25f * rev) == hal::to_revolutions(-1'000, encoder));
    // Full scale of a 12-bit, 270 degree potentiometer: 3/4 of a turn
    expect((0.75f * rev) == hal::to_revolutions(4'096, potentiometer));
    static_assert(hal::to_revolutions(0, encoder) == (0.0f * rev));
  };
}

// =============================================================================
// accelerometer
// =============================================================================

class test_accelerometer : public hal::accelerometer
{
public:
  hal::accelerometer::read_t returned_value{
    .x = 0.0f * (m / pow<2>(s)),
    .y = 0.0f * (m / pow<2>(s)),
    .z = 9.81f * (m / pow<2>(s)),
  };

private:
  hal::accelerometer::read_t driver_read() override
  {
    return returned_value;
  }
};

void accelerometer_test() noexcept
{
  using namespace boost::ut;

  "accelerometer::read() returns x, y, z values from driver"_test = [&]() {
    // Setup
    test_accelerometer test;
    test.returned_value = {
      .x = 1.0f * (m / pow<2>(s)),
      .y = 2.0f * (m / pow<2>(s)),
      .z = 3.0f * (m / pow<2>(s)),
    };

    // Exercise
    auto result = test.read();

    // Verify
    expect((1.0f * (m / pow<2>(s))) == result.x);
    expect((2.0f * (m / pow<2>(s))) == result.y);
    expect((3.0f * (m / pow<2>(s))) == result.z);
  };
}

// =============================================================================
// magnetometer
// =============================================================================

class test_magnetometer : public hal::magnetometer
{
public:
  hal::magnetometer::read_t returned_value{
    .x = 0.0f * T,
    .y = 0.0f * T,
    .z = 0.0f * T,
  };

private:
  hal::magnetometer::read_t driver_read() override
  {
    return returned_value;
  }
};

void magnetometer_test() noexcept
{
  using namespace boost::ut;

  "magnetometer::read() returns x, y, z values from driver"_test = [&]() {
    // Setup
    test_magnetometer test;
    test.returned_value = {
      .x = 0.1f * T,
      .y = 0.2f * T,
      .z = 0.3f * T,
    };

    // Exercise
    auto result = test.read();

    // Verify
    expect((0.1f * T) == result.x);
    expect((0.2f * T) == result.y);
    expect((0.3f * T) == result.z);
  };
}

// =============================================================================
// gyroscope
// =============================================================================

class test_gyroscope : public hal::gyroscope
{
public:
  hal::gyroscope::read_t returned_value{
    .x = 0.0f * (rev / s),
    .y = 0.0f * (rev / s),
    .z = 0.0f * (rev / s),
  };

private:
  hal::gyroscope::read_t driver_read() override
  {
    return returned_value;
  }
};

void gyroscope_test() noexcept
{
  using namespace boost::ut;

  "gyroscope::read() returns x, y, z values from driver"_test = [&]() {
    // Setup
    test_gyroscope test;
    test.returned_value = {
      .x = 10.0f * (rev / s),
      .y = 20.0f * (rev / s),
      .z = 30.0f * (rev / s),
    };

    // Exercise
    auto result = test.read();

    // Verify
    expect((10.0f * (rev / s)) == result.x);
    expect((20.0f * (rev / s)) == result.y);
    expect((30.0f * (rev / s)) == result.z);
  };
}

// =============================================================================
// temperature_sensor
// =============================================================================

class test_temperature_sensor : public hal::temperature_sensor
{
public:
  hal::kelvin returned_value = delta<K>(298.15f);

private:
  hal::kelvin driver_read() override
  {
    return returned_value;
  }
};

void temperature_sensor_test() noexcept
{
  using namespace boost::ut;

  "temperature_sensor::read() returns value from driver"_test = [&]() {
    // Setup
    test_temperature_sensor test;
    test.returned_value = delta<K>(373.15f);

    // Exercise
    auto result = test.read();

    // Verify
    expect(delta<K>(373.15f) == result);
  };
}

}  // namespace

int main()
{
  current_sensor_test();
  volt_sensor_test();
  distance_sensor_test();
  angular_velocity_sensor_test();
  rotation_sensor_test();
  accelerometer_test();
  magnetometer_test();
  gyroscope_test();
  temperature_sensor_test();
}
