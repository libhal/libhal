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
// Conversions are constexpr, so most checks run at compile time
static_assert(hal::upercent16(0.5f).value() == 32'768);
static_assert(hal::upercent16(0.25f).value() == 16'384);
static_assert(hal::upercent16(1.0f).value() == 65'535);
static_assert(hal::upercent16(2.0f).value() == 65'535);
static_assert(hal::upercent16(-1.0f).value() == 0);
static_assert(hal::upercent16(0.25).value() == 16'384);  // double too
static_assert(hal::upercent8(0.5f).value() == 128);
static_assert(hal::upercent32(1.0f).value() == 4'294'967'295U);
static_assert(hal::upercent16(hal::u16{ 1'234 }).value() == 1'234);
static_assert(hal::upercent16().value() == 0);

static_assert(hal::upercent16(hal::scale{ 25, 100 }).value() == 16'384);
static_assert(hal::upercent16(hal::scale{ 100, 100 }).value() == 65'535);
static_assert(hal::upercent16(hal::scale{ 250, 100 }).value() == 65'535);
static_assert(hal::upercent16(hal::scale{ 1'500, 1'000, 2'000 }).value() ==
              32'768);
static_assert(hal::upercent16(hal::scale{ 500, 1'000, 2'000 }).value() == 0);
static_assert(hal::upercent16(hal::scale{ 5, 0 }).value() == 0);
static_assert(hal::upercent16(hal::scale<hal::u32>{ 1'000'000, 4'000'000 })
                .value() == 16'384);
static_assert(hal::upercent16(hal::scale<hal::i16>{ 0, -100, 100 }).value() ==
              32'768);
static_assert(
  hal::upercent16(hal::scale<hal::i16>{ -100, -100, 100 }).value() == 0);
static_assert(hal::upercent16(hal::scale<hal::i16>{ 32'767, -32'768, 32'767 })
                .value() == 65'535);
static_assert(hal::upercent16(hal::scale<hal::i32>{ -1, -3, 1 }).value() ==
              32'768);
static_assert(hal::spercent16(hal::scale<hal::i16>{ -32'768, -32'768, 32'767 })
                .value() == -32'767);
static_assert(hal::spercent16(hal::scale<hal::i32>{ 0, -1'000'000, 1'000'000 })
                .value() == 0);
static_assert(hal::upercent16(hal::scale<float>{ 1.65f, 0.0f, 3.3f }).value() ==
              32'768);
static_assert(hal::upercent32(hal::scale{ 1, 2 }).value() == 2'147'483'648U);

static_assert(hal::spercent16(0.5f).value() == 16'384);
static_assert(hal::spercent16(-0.5f).value() == -16'384);
static_assert(hal::spercent16(-3.0f).value() == -32'767);
static_assert(hal::spercent16(3.0f).value() == 32'767);
static_assert(hal::spercent16(hal::i16{ -32'768 }).value() == -32'767);
static_assert(hal::spercent16(hal::i16{ -32'767 }).value() == -32'767);
static_assert(hal::spercent8(hal::i8{ -128 }).value() == -127);
static_assert(hal::spercent32(std::numeric_limits<hal::i32>::min()).value() ==
              -2'147'483'647);
static_assert(hal::spercent16(hal::scale{ 0, 4'095 }).value() == -32'767);
static_assert(hal::spercent16(hal::scale{ 4'095, 4'095 }).value() == 32'767);
static_assert(hal::spercent16(hal::scale{ 50, 100 }).value() == 0);
static_assert(hal::spercent16(hal::scale{ 25, 100 }).value() == -16'384);
static_assert(hal::spercent16(hal::scale{ 75, 100 }).value() == 16'384);
static_assert(
  hal::spercent16(hal::scale<hal::i16>{ -512, -512, 512 }).value() == -32'767);
static_assert(hal::spercent16(hal::scale<float>{ 0.0f, -1.0f, 1.0f }).value() ==
              0);
static_assert(hal::spercent8(hal::scale{ 0, 10 }).value() == -127);

// No implicit conversion from an integer: an unscaled 25 can't pass as one
static_assert(not std::is_convertible_v<int, hal::upercent16>);
static_assert(not std::is_convertible_v<hal::u16, hal::upercent16>);
static_assert(not std::is_convertible_v<int, hal::spercent16>);
static_assert(std::is_constructible_v<hal::upercent16, hal::u16>);
static_assert(std::is_convertible_v<float, hal::upercent16>);
static_assert(std::is_convertible_v<hal::scale<>, hal::upercent16>);
// Without a type, a scale holds u16s
static_assert(std::is_same_v<decltype(hal::scale{ 25, 100 }), hal::scale<>>);
static_assert(std::is_same_v<decltype(hal::scale{ 1, 2, 3 }), hal::scale<>>);

void units_test()
{
  using namespace boost::ut;

  "a fraction known only at run time converts"_test = []() {
    // Setup
    float volatile fraction = 0.75f;

    // Exercise
    hal::upercent16 const unsigned_percent = fraction;
    hal::spercent16 const signed_percent = -fraction;

    // Verify
    expect(that % 49'151 == unsigned_percent.value());
    expect(that % -24'575 == signed_percent.value());
  };

  "NaN is 0%"_test = []() {
    // Setup
    float volatile nan = std::numeric_limits<float>::quiet_NaN();

    // Exercise + Verify
    expect(that % 0 == hal::upercent16(nan).value());
    expect(that % 0 == hal::spercent16(nan).value());
    // In a float scale's value or either bound
    expect(that % 0 ==
           hal::upercent16(hal::scale<float>{ nan, 0.0f, 1.0f }).value());
    expect(that % 0 ==
           hal::spercent16(hal::scale<float>{ nan, 0.0f, 1.0f }).value());
    expect(that % 0 ==
           hal::upercent16(hal::scale<float>{ 0.5f, nan, 1.0f }).value());
    expect(that % 0 ==
           hal::spercent16(hal::scale<float>{ 0.5f, 0.0f, nan }).value());
  };

  "a scale known only at run time converts and clamps"_test = []() {
    // Setup
    hal::u16 volatile value = 30;
    hal::u16 volatile upper = 120;

    // Exercise
    hal::upercent16 const percent = hal::scale{ value, upper };
    hal::upercent16 const clamped = hal::scale{ upper, value };

    // Verify
    expect(that % 16'384 == percent.value());
    expect(that % 65'535 == clamped.value());
  };

  "percentages compare by value"_test = []() {
    // Exercise + Verify
    expect(hal::upercent16(0.5f) == hal::upercent16(hal::scale{ 1, 2 }));
    expect(hal::upercent16(0.5f) != hal::upercent16(0.25f));
  };
}
}  // namespace

int main()
{
  units_test();
}
