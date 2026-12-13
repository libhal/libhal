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
};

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
}  // namespace

int main()
{
  adc16_test();
  adc24_test();
  dac16_test();
}
