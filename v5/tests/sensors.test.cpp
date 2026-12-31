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

/// A reading of `Q` with this value in Q's unit
template<class Q>
constexpr Q reading(hal::i64 p_value)
{
  return p_value * Q::reference;
}

/// A temperature reading. Kelvin is an offset unit, so it's built with delta
/// rather than `value * unit`.
constexpr hal::nanokelvin temperature(hal::i64 p_value)
{
  return delta<si::nano<si::kelvin>>(p_value);
}

// =============================================================================
// current_sensor
// =============================================================================

class test_current_sensor : public hal::current_sensor
{
public:
  hal::microamperes returned_value = reading<hal::microamperes>(1'500'000);

private:
  hal::microamperes driver_read() override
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
    test.returned_value = reading<hal::microamperes>(-2'500'001);

    // Exercise
    auto result = test.read();

    // Verify
    expect(reading<hal::microamperes>(-2'500'001) == result);
  };

  "to_milliamperes() rounds to the nearest milliampere"_test = [&]() {
    // Exercise + Verify
    expect(that % 2 == hal::to_milliamperes(reading<hal::microamperes>(1'500))
                         .numerical_value_in(mA));
    expect(that % 1 == hal::to_milliamperes(reading<hal::microamperes>(1'499))
                         .numerical_value_in(mA));
    expect(that % -2 == hal::to_milliamperes(reading<hal::microamperes>(-1'500))
                          .numerical_value_in(mA));
    static_assert(
      std::same_as<decltype(hal::to_milliamperes(hal::microamperes{})),
                   quantity<si::milli<si::ampere>, hal::i64>>);
  };

  "to_amperes<float>() keeps the fraction"_test = [&]() {
    // Exercise
    auto const amps =
      hal::to_amperes<float>(reading<hal::microamperes>(-2'500'000));

    // Verify
    expect(that % -2.5f == amps.numerical_value_in(A));
    expect(that % -3 == hal::to_amperes(reading<hal::microamperes>(-2'500'000))
                          .numerical_value_in(A));
  };

  "the product of two readings doesn't overflow"_test = [&]() {
    // Setup
    // 48 V at 50 A, 2.4 kW, which overflows an i32 in µW
    auto const current = reading<hal::microamperes>(50'000'000);
    auto const voltage = reading<hal::microvolts>(48'000'000);

    // Exercise
    auto const power = current * voltage;

    // Verify
    expect(that % 2'400'000'000'000'000 ==
           power.numerical_value_in(si::pico<si::watt>));
  };
}

// =============================================================================
// volt_sensor
// =============================================================================

class test_volt_sensor : public hal::volt_sensor
{
public:
  hal::microvolts returned_value = reading<hal::microvolts>(3'300'000);

private:
  hal::microvolts driver_read() override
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
    test.returned_value = reading<hal::microvolts>(5'000'000);

    // Exercise
    auto result = test.read();

    // Verify
    expect(reading<hal::microvolts>(5'000'000) == result);
  };

  "to_volts() and to_millivolts() convert a reading"_test = [&]() {
    // Setup
    auto const voltage = reading<hal::microvolts>(3'300'400);

    // Exercise + Verify
    expect(that % 3 == hal::to_volts(voltage).numerical_value_in(V));
    expect(that % 3.3004f ==
           hal::to_volts<float>(voltage).numerical_value_in(V));
    expect(that % 3'300 == hal::to_millivolts(voltage).numerical_value_in(mV));
  };
}

// =============================================================================
// distance_sensor
// =============================================================================

class test_distance_sensor : public hal::distance_sensor
{
public:
  hal::micrometers returned_value = reading<hal::micrometers>(1'000'000);

private:
  hal::micrometers driver_read() override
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
    test.returned_value = reading<hal::micrometers>(500'000);

    // Exercise
    auto result = test.read();

    // Verify
    expect(reading<hal::micrometers>(500'000) == result);
  };

  "to_meters() and to_millimeters() convert a reading"_test = [&]() {
    // Setup
    auto const length = reading<hal::micrometers>(1'234'567);

    // Exercise + Verify
    expect(that % 1 == hal::to_meters(length).numerical_value_in(m));
    expect(that % 1'235 == hal::to_millimeters(length).numerical_value_in(mm));
    expect(that % 1234.567f ==
           hal::to_millimeters<float>(length).numerical_value_in(mm));
  };
}

// =============================================================================
// angular_velocity_sensor
// =============================================================================

class test_angular_velocity_sensor : public hal::angular_velocity_sensor
{
public:
  hal::microdegrees_per_second returned_value =
    reading<hal::microdegrees_per_second>(90'000'000);

private:
  hal::microdegrees_per_second driver_read() override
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
    test.returned_value = reading<hal::microdegrees_per_second>(-180'000'000);

    // Exercise
    auto result = test.read();

    // Verify
    expect(reading<hal::microdegrees_per_second>(-180'000'000) == result);
  };

  "to_degrees_per_second() and to_rpm() convert a reading"_test = [&]() {
    // Setup
    // 1,000 rpm is 6,000 degrees per second
    auto const speed = reading<hal::microdegrees_per_second>(6'000'000'000);

    // Exercise + Verify
    expect(that % 6'000 == hal::to_degrees_per_second(speed).numerical_value_in(
                             angular::degree / s));
    expect(that % 1'000 ==
           hal::to_rpm(speed).numerical_value_in(angular::revolution / min));
    expect(that % 0.5f ==
           hal::to_rpm<float>(reading<hal::microdegrees_per_second>(3'000'000))
             .numerical_value_in(angular::revolution / min));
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

  "to_microdegrees() converts counts with the scale"_test = [&]() {
    // Setup
    constexpr hal::rotation_scale encoder{ .counts = 4'000, .revolutions = 1 };
    constexpr hal::rotation_scale potentiometer{ .counts = 16'384,
                                                 .revolutions = 3 };
    constexpr hal::rotation_scale sevenths{ .counts = 7, .revolutions = 1 };
    auto const angle = [](hal::i64 p_count, hal::rotation_scale p_scale) {
      return hal::to_microdegrees(p_count, p_scale)
        .numerical_value_in(hal::microdegrees::unit);
    };

    // Exercise + Verify
    // 2.5 turns forward, and a quarter turn back
    expect(that % 900'000'000 == angle(10'000, encoder));
    expect(that % -90'000'000 == angle(-1'000, encoder));
    // Full scale of a 12-bit, 270 degree potentiometer
    expect(that % 270'000'000 == angle(4'096, potentiometer));
    // 1/7 of a turn is 51.4285714... degrees, which rounds toward zero
    expect(that % 51'428'571 == angle(1, sevenths));
    expect(that % -51'428'571 == angle(-1, sevenths));
    // 2/7 of a turn is 102.8571428... degrees, which rounds away from zero
    expect(that % 102'857'143 == angle(2, sevenths));
    expect(that % -102'857'143 == angle(-2, sevenths));
    static_assert(hal::to_microdegrees(0, encoder) == hal::microdegrees{});
  };

  "to_microdegrees() doesn't overflow before its result does"_test = [&]() {
    // Setup
    constexpr hal::rotation_scale encoder{ .counts = 4'000, .revolutions = 1 };
    // 25 billion turns and a quarter
    constexpr hal::i64 count = (25'000'000'000 * 4'000) + 1'000;

    // Exercise
    auto const forward = hal::to_microdegrees(count, encoder);
    auto const backward = hal::to_microdegrees(-count, encoder);

    // Verify
    constexpr hal::i64 expected = (25'000'000'000 * 360'000'000) + 90'000'000;
    expect(that % expected ==
           forward.numerical_value_in(hal::microdegrees::unit));
    expect(that % -expected ==
           backward.numerical_value_in(hal::microdegrees::unit));
  };

  "an angle converts to a fraction of a turn"_test = [&]() {
    // Setup
    constexpr hal::rotation_scale encoder{ .counts = 4'000, .revolutions = 1 };

    // Exercise
    auto const forward = hal::to_microdegrees(10'000, encoder);
    auto const backward = hal::to_microdegrees(-1'000, encoder);

    // Verify
    expect(that % 2.5f == forward.in<float>(rev).numerical_value_in(rev));
    expect(that % -0.25f == backward.in<float>(rev).numerical_value_in(rev));
  };
}

// =============================================================================
// accelerometer
// =============================================================================

class test_accelerometer : public hal::accelerometer
{
public:
  hal::accelerometer::read_t returned_value{
    .x = reading<hal::micro_gravity>(0),
    .y = reading<hal::micro_gravity>(0),
    .z = reading<hal::micro_gravity>(1'000'000),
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
      .x = reading<hal::micro_gravity>(1),
      .y = reading<hal::micro_gravity>(-2'000'000),
      .z = reading<hal::micro_gravity>(16'000'000),
    };

    // Exercise
    auto result = test.read();

    // Verify
    expect(reading<hal::micro_gravity>(1) == result.x);
    expect(reading<hal::micro_gravity>(-2'000'000) == result.y);
    expect(reading<hal::micro_gravity>(16'000'000) == result.z);
  };

  "gravity conversions convert an axis"_test = [&]() {
    // Setup
    auto const one_g = reading<hal::micro_gravity>(1'000'000);
    auto const tilt = reading<hal::micro_gravity>(-707'107);

    // Exercise + Verify
    expect(that % 1 ==
           hal::to_gravity(one_g).numerical_value_in(hal::standard_gravity));
    expect(that % -707 == hal::to_milli_gravity(tilt).numerical_value_in(
                            si::milli<hal::standard_gravity>));
    // 9.80665 m/s², rounded
    expect(that % 10 ==
           hal::to_meters_per_second_squared(one_g).numerical_value_in(
             m / pow<2>(s)));
    expect(that % 9.80665f ==
           hal::to_meters_per_second_squared<float>(one_g).numerical_value_in(
             m / pow<2>(s)));
  };
}

// =============================================================================
// magnetometer
// =============================================================================

class test_magnetometer : public hal::magnetometer
{
public:
  hal::magnetometer::read_t returned_value{
    .x = reading<hal::nanoteslas>(0),
    .y = reading<hal::nanoteslas>(0),
    .z = reading<hal::nanoteslas>(0),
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
      .x = reading<hal::nanoteslas>(25'000),
      .y = reading<hal::nanoteslas>(-5'000),
      .z = reading<hal::nanoteslas>(-42'150),
    };

    // Exercise
    auto result = test.read();

    // Verify
    expect(reading<hal::nanoteslas>(25'000) == result.x);
    expect(reading<hal::nanoteslas>(-5'000) == result.y);
    expect(reading<hal::nanoteslas>(-42'150) == result.z);
    expect(that % -42 ==
           hal::to_microteslas(result.z).numerical_value_in(si::micro<T>));
  };
}

// =============================================================================
// gyroscope
// =============================================================================

class test_gyroscope : public hal::gyroscope
{
public:
  hal::gyroscope::read_t returned_value{
    .x = reading<hal::microdegrees_per_second>(0),
    .y = reading<hal::microdegrees_per_second>(0),
    .z = reading<hal::microdegrees_per_second>(0),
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
      .x = reading<hal::microdegrees_per_second>(10'000'000),
      .y = reading<hal::microdegrees_per_second>(-20'000'000),
      .z = reading<hal::microdegrees_per_second>(2'000'000'000),
    };

    // Exercise
    auto result = test.read();

    // Verify
    expect(reading<hal::microdegrees_per_second>(10'000'000) == result.x);
    expect(reading<hal::microdegrees_per_second>(-20'000'000) == result.y);
    expect(reading<hal::microdegrees_per_second>(2'000'000'000) == result.z);
  };
}

// =============================================================================
// temperature_sensor
// =============================================================================

class test_temperature_sensor : public hal::temperature_sensor
{
public:
  hal::nanokelvin returned_value = temperature(298'150'000'000);

private:
  hal::nanokelvin driver_read() override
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
    test.returned_value = temperature(373'150'000'000);

    // Exercise
    auto result = test.read();

    // Verify
    expect(temperature(373'150'000'000) == result);
  };

  "to_kelvin() and to_millikelvin() convert a reading"_test = [&]() {
    // Setup
    // 25.0078125 °C, one 1/128 °C step past 25 °C
    auto const warm = temperature(298'157'812'500);

    // Exercise + Verify
    expect(that % 298 == hal::to_kelvin(warm).numerical_value_in(K));
    expect(that % std::abs(hal::to_kelvin<float>(warm).numerical_value_in(K) -
                           298.1578125f) <
           0.0001f);
    expect(that % 298'158 == hal::to_millikelvin(warm).numerical_value_in(mK));
  };

  "zero_celsius plus a Celsius difference is a reading"_test = [&]() {
    // Setup
    constexpr hal::nanokelvin one_degree = delta<deg_C>(1);

    // Exercise
    auto const warm = hal::zero_celsius + (25 * one_degree);
    auto const cold = hal::zero_celsius + (-40 * one_degree);

    // Verify
    expect(temperature(273'150'000'000) == hal::zero_celsius);
    expect(temperature(298'150'000'000) == warm);
    expect(temperature(233'150'000'000) == cold);
  };

  "celsius() makes a reading from a temperature"_test = [&]() {
    // Exercise
    constexpr auto warm = hal::celsius(25);
    constexpr auto cold = hal::celsius(-40);
    constexpr auto from_unsigned = hal::celsius(hal::byte{ 200 });

    // Verify
    expect(hal::zero_celsius == hal::celsius(0));
    expect(temperature(298'150'000'000) == warm);
    expect(temperature(233'150'000'000) == cold);
    expect(temperature(473'150'000'000) == from_unsigned);
  };

  "celsius_difference() has no offset"_test = [&]() {
    // Exercise
    constexpr auto difference = hal::celsius_difference(5);
    constexpr auto negative = hal::celsius_difference(-5);
    constexpr auto step = hal::celsius_difference(1) / 16;

    // Verify
    expect(temperature(5'000'000'000) == difference);
    expect(temperature(-5'000'000'000) == negative);
    expect(temperature(62'500'000) == step);
    expect(hal::celsius(35) == hal::celsius(40) - difference);
  };

  "celsius functions take constants with a fraction"_test = [&]() {
    // Exercise
    // These are evaluated when the test is compiled
    auto const body = hal::celsius(36.6);
    auto const cold = hal::celsius(-0.1);
    auto const step = hal::celsius_difference(0.0625);
    auto const negative = hal::celsius_difference(-0.0625);
    auto const smallest = hal::celsius_difference(0.000'000'001);

    // Verify
    expect(temperature(309'750'000'000) == body);
    expect(temperature(273'050'000'000) == cold);
    expect(temperature(62'500'000) == step);
    expect(temperature(-62'500'000) == negative);
    expect(temperature(1) == smallest);
    expect(hal::celsius(30) == hal::celsius(30.0));
  };

  "to_celsius() converts a reading to the Celsius scale"_test = [&]() {
    // Setup
    auto const freezing = temperature(273'150'000'000);
    auto const warm = temperature(298'157'812'500);
    auto const cold = temperature(233'150'000'000);

    // Exercise
    auto const in_celsius = [](hal::nanokelvin p_temperature) {
      return hal::to_celsius(p_temperature)
        .quantity_from(si::ice_point)
        .numerical_value_in(si::degree_Celsius);
    };

    // Verify
    expect(that % 0 == in_celsius(freezing));
    expect(that % 25 == in_celsius(warm));
    expect(that % -40 == in_celsius(cold));
    expect(that % std::abs(hal::to_celsius<float>(warm)
                             .quantity_from(si::ice_point)
                             .numerical_value_in(si::degree_Celsius) -
                           25.0078125f) <
           0.0001f);
    // The point converts back to kelvin with the offset, not as a difference:
    // 25 °C is 298.15 K, which is 298,150 mK from absolute zero.
    expect(that % 298'150 == hal::to_celsius(warm)
                               .quantity_from(si::absolute_zero)
                               .numerical_value_in(mK));
  };

  "to_millicelsius() returns a plain number"_test = [&]() {
    // Exercise
    auto const freezing = hal::to_millicelsius(hal::celsius(0));
    auto const warm = hal::to_millicelsius(hal::celsius(23.4375));
    auto const cold = hal::to_millicelsius(hal::celsius(-0.5));
    auto const small = hal::to_millicelsius<hal::i32>(hal::celsius(-40));
    auto const fraction = hal::to_millicelsius<float>(hal::celsius(0.0625));

    // Verify
    static_assert(std::same_as<decltype(warm), hal::i64 const>);
    static_assert(std::same_as<decltype(small), hal::i32 const>);
    expect(that % 0 == freezing);
    expect(that % 23'438 == warm);
    expect(that % -500 == cold);
    expect(that % -40'000 == small);
    expect(that % std::abs(fraction - 62.5f) < 0.0001f);
  };
}

// =============================================================================
// pressure_sensor
// =============================================================================

class test_pressure_sensor : public hal::pressure_sensor
{
public:
  hal::micropascals returned_value = reading<hal::micropascals>(0);

private:
  hal::micropascals driver_read() override
  {
    return returned_value;
  }
};

void pressure_sensor_test() noexcept
{
  using namespace boost::ut;

  "pressure_sensor::read() returns value from driver"_test = [&]() {
    // Setup
    test_pressure_sensor test;
    // One standard atmosphere
    test.returned_value = reading<hal::micropascals>(101'325'000'000);

    // Exercise
    auto result = test.read();

    // Verify
    expect(reading<hal::micropascals>(101'325'000'000) == result);
  };

  "to_pascals() rounds to the nearest pascal"_test = [&]() {
    // Exercise + Verify
    expect(that % 101'325 ==
           hal::to_pascals(reading<hal::micropascals>(101'325'499'999))
             .numerical_value_in(Pa));
    expect(that % 101'326 ==
           hal::to_pascals(reading<hal::micropascals>(101'325'500'000))
             .numerical_value_in(Pa));
    // Offset error can make a reading near a vacuum negative
    expect(that % -3 == hal::to_pascals(reading<hal::micropascals>(-2'500'000))
                          .numerical_value_in(Pa));
    static_assert(std::same_as<decltype(hal::to_pascals(hal::micropascals{})),
                               quantity<si::pascal, hal::i64>>);
  };

  "to_hectopascals() converts a reading"_test = [&]() {
    // Setup
    // 1013.25 hPa
    auto const sea_level = reading<hal::micropascals>(101'325'000'000);

    // Exercise + Verify
    expect(that % 1013 == hal::to_hectopascals(sea_level).numerical_value_in(
                            si::hecto<si::pascal>));
    expect(that %
             std::abs(hal::to_hectopascals<float>(sea_level).numerical_value_in(
                        si::hecto<si::pascal>) -
                      1013.25f) <
           0.001f);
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
  pressure_sensor_test();
}
