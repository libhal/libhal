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

// Percentages and scales that must not compile.

#include "fixtures.hpp"

void integer_is_not_a_percentage(hal::pwm16_channel p_channel)
{
  // expected-error@+1 {{no viable conversion}}
  p_channel.duty_cycle(25);
}

void u16_is_not_a_percentage(hal::pwm16_channel p_channel, hal::u16 p_raw)
{
  // expected-error@+1 {{no viable conversion}}
  p_channel.duty_cycle(p_raw);
}

void untyped_scale_wont_narrow(hal::u32 p_ticks)
{
  // expected-error@+1 {{cannot be narrowed}}
  [[maybe_unused]] hal::scale const scale{ p_ticks, 100 };
}

void integer_is_not_a_power(hal::i16 p_raw)
{
  // expected-error@+1 {{no viable conversion}}
  [[maybe_unused]] hal::spercent16 const power = p_raw;
}

// A fraction has to be a constant, so that the compiler does the math.
hal::nanokelvin celsius_from_variable(double p_degrees)
{
  // expected-error@+1 {{is not a constant expression}}
  return hal::celsius(p_degrees);
}

hal::nanokelvin celsius_difference_from_variable(float p_degrees)
{
  // expected-error@+1 {{is not a constant expression}}
  return hal::celsius_difference(p_degrees);
}
