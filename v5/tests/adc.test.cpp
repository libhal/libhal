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

namespace {
class test_adc16 : public hal::adc16
{
public:
  constexpr static hal::u16 returned_position = ((1U << 16U) - 1U) / 2U;

private:
  hal::u16 driver_read() override
  {
    return returned_position;
  }
};

void adc16_test() noexcept
{
  using namespace boost::ut;

  "::read()"_test = [&]() {
    // Setup
    test_adc16 test;

    // Exercise
    auto sample = test.read();

    // Verify
    expect(that % test_adc16::returned_position == sample);
  };
};

class test_adc24 : public hal::adc24
{
public:
  constexpr static hal::u32 returned_position = ((1U << 24U) - 1U) / 2U;

private:
  hal::u32 driver_read() override
  {
    return returned_position;
  }
};

void adc24_test() noexcept
{
  using namespace boost::ut;

  "::read()"_test = [&]() {
    // Setup
    test_adc24 test;

    // Exercise
    auto sample = test.read();

    // Verify
    expect(that % test_adc24::returned_position == sample);
  };
}

/// Keeps the level it was last written
class test_dac16 final : public hal::dac16
{
public:
  hal::upercent16 level{};

private:
  void driver_write(hal::upercent16 p_level) override
  {
    level = p_level;
  }
};

void dac16_test() noexcept
{
  using namespace boost::ut;

  "dac16::write() converts fractions and scales to a 16-bit level"_test = []() {
    // Setup
    test_dac16 test;
    hal::dac16& dac = test;

    // Exercise + Verify
    dac.write(0.25f);
    expect(that % 16'384 == test.level.value());
    dac.write(hal::scale{ 445, 1000 });
    expect(that % 29'163 == test.level.value());
    dac.write(1.5f);
    expect(that % 65'535 == test.level.value());
    dac.write(hal::upercent16(0));
    expect(that % 0 == test.level.value());
  };
}

/// Counts up from 1 for each sample. Runs at divisions of 1 MHz.
class test_stream_adc16 final : public hal::stream_adc16
{
private:
  hal::hertz driver_rate(std::optional<hal::hertz> p_rate) override
  {
    constexpr hal::u32 clock = 1'000'000;
    if (p_rate) {
      m_divider = clock / p_rate->numerical_value_in(hal::hertz::unit);
    }
    return (clock / m_divider) * hal::hertz::unit;
  }

  void driver_read(mem::scatter_span<hal::u16> p_samples) override
  {
    for (auto& sample : p_samples) {
      m_last++;
      sample = m_last;
    }
  }

  hal::u32 m_divider = 1'000;
  hal::u16 m_last = 0;
};

void stream_adc16_test()
{
  using namespace boost::ut;

  "rate() reports the rate reached"_test = []() {
    // Setup
    test_stream_adc16 test;

    // Exercise
    auto const initial = test.rate();
    auto const reached = test.rate(44'100 * hal::hertz::unit);

    // Verify
    expect((1'000 * hal::hertz::unit) == initial);
    // 1 MHz / 22
    expect((45'454 * hal::hertz::unit) == reached);
    expect(reached == test.rate());
  };

  "read() fills every chunk in order"_test = []() {
    // Setup
    test_stream_adc16 test;
    std::array<hal::u16, 2> first{};
    std::array<hal::u16, 3> second{};

    // Exercise
    test.read({ std::span(first), std::span(second) });

    // Verify
    expect(first == std::array<hal::u16, 2>{ 1, 2 });
    expect(second == std::array<hal::u16, 3>{ 3, 4, 5 });
  };
}

/// Keeps the samples it was given. Its rate can't change.
class test_stream_dac16 final : public hal::stream_dac16
{
public:
  std::vector<hal::u16> played{};

private:
  hal::hertz driver_rate(std::optional<hal::hertz>) override
  {
    return 48'000 * hal::hertz::unit;
  }

  void driver_write(mem::scatter_span<hal::u16 const> p_samples) override
  {
    for (auto const sample : p_samples) {
      played.push_back(sample);
    }
  }
};

void stream_dac16_test()
{
  using namespace boost::ut;

  "rate() reports a fixed rate"_test = []() {
    // Setup
    test_stream_dac16 test;

    // Exercise
    auto const reached = test.rate(44'100 * hal::hertz::unit);

    // Verify
    expect((48'000 * hal::hertz::unit) == reached);
    expect((48'000 * hal::hertz::unit) == test.rate());
  };

  "write() plays every chunk in order"_test = []() {
    // Setup
    test_stream_dac16 test;
    std::array<hal::u16, 2> const first{ 0, 0x8000 };
    std::array<hal::u16, 1> const second{ 0xFFFF };

    // Exercise
    test.write({ std::span(first), std::span(second) });

    // Verify
    expect(test.played == std::vector<hal::u16>{ 0, 0x8000, 0xFFFF });
  };
}
}  // namespace

int main()
{
  adc16_test();
  adc24_test();
  dac16_test();
  stream_adc16_test();
  stream_dac16_test();
}
