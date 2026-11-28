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

// Lifetime analysis of the PWM channel views: what Clang catches, what it
// doesn't yet, and that ordinary use stays clean. The views' accessors take
// the view as an explicit object parameter, so a channel or slice of a
// temporary view is tied to the pwm16, not to the temporary.

#include "fixtures.hpp"

// ---- caught ----------------------------------------------------------------

hal::pwm16_channel_view view_outlives_pwm()
{
  fake_pwm16 local;
  // expected-error@+2 {{is returned}}
  // expected-error@+1 {{address of stack memory}}
  return local.channels();
}

hal::pwm16_channel_view subspan_outlives_pwm()
{
  fake_pwm16 local;
  // Only Clang's returned-stack-address warning reports this one; the
  // lifetime safety analysis doesn't follow the slice.
  // expected-error@+1 {{address of stack memory}}
  return local.channels().subspan(1, 2);
}

// ---- known gaps: not caught yet --------------------------------------------
//
// Neither the lifetime safety analysis nor the returned-stack-address warning
// follows a channel taken with operator[], which has an explicit object
// parameter and returns a different pointer type than the view. A static
// pwm16, the usual case on a microcontroller, never dangles. If one of these
// starts being caught, mark the diagnostics it reports.

hal::pwm16_channel channel_outlives_pwm()
{
  fake_pwm16 local;
  return local.channels()[0];
}

servo driver_outlives_pwm()
{
  fake_pwm16 local;
  return servo(local.channels()[2]);
}

hal::pwm16_channel channel_outlives_owner()
{
  auto owner = hal::make_owner<fake_pwm16>(std::pmr::new_delete_resource());
  return owner->channels()[0];
}

// ---- clean -----------------------------------------------------------------

hal::pwm16_channel channel_of_static_pwm()
{
  return g_pwm.channels()[1];
}

hal::pwm16_channel channel_of_function_static_pwm()
{
  static fake_pwm16 pwm;
  return pwm.channels().last(1)[0];
}

servo driver_on_static_pwm()
{
  return servo(g_pwm.channels()[3]);
}

void use_in_scope()
{
  fake_pwm16 pwm;
  // Channels and views kept from a temporary view stay tied to the pwm
  auto const channel = pwm.channels()[0];
  auto const pair = pwm.channels().first(2);
  channel.duty_cycle(hal::upercent16(1));
  pair.duty_cycles(
    std::array<hal::upercent16, 2>{ hal::upercent16(1), hal::upercent16(2) });
  for (auto const each : pwm.channels()) {
    each.duty_cycle(hal::upercent16(0));
  }
  servo const arm(pwm.channels()[3]);
  arm.position(hal::upercent16(5));
}

hal::pwm16_channel channel_of_static_ref()
{
  hal::static_ref<fake_pwm16> pwm = g_pwm;
  return pwm->channels()[0];
}
