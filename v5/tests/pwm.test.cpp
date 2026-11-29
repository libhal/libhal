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

namespace {
/// Four outputs that record every call
class fake_pwm16 final : public hal::pwm16
{
public:
  struct batch
  {
    hal::u8 first;
    std::vector<hal::u16> duty_cycles;
  };

  std::array<hal::u16, 4> duty_cycles{};
  std::vector<hal::u8> single_writes;
  std::vector<batch> batches;
  hal::hertz set_frequency = 0 * si::hertz;

private:
  hal::u8 driver_channel_count() override
  {
    return 4;
  }

  void driver_frequency(hal::hertz p_frequency) override
  {
    set_frequency = p_frequency;
  }

  hal::hertz driver_read_frequency() override
  {
    return 20'000 * si::hertz;
  }

  void driver_duty_cycle(hal::u8 p_channel,
                         hal::upercent16 p_duty_cycle) override
  {
    single_writes.push_back(p_channel);
    duty_cycles.at(p_channel) = p_duty_cycle.value();
  }

  void driver_duty_cycles(
    hal::u8 p_first,
    std::span<hal::upercent16 const> p_duty_cycles) override
  {
    batch recorded{ .first = p_first, .duty_cycles = {} };
    for (auto const each : p_duty_cycles) {
      recorded.duty_cycles.push_back(each.value());
    }
    batches.push_back(recorded);
    for (std::size_t index = 0; index < p_duty_cycles.size(); index++) {
      duty_cycles.at(p_first + index) = p_duty_cycles[index].value();
    }
  }
};

/// Two outputs that keep the default one-at-a-time batch write
class plain_pwm16 final : public hal::pwm16
{
public:
  std::array<hal::u16, 2> duty_cycles{};
  std::vector<hal::u8> single_writes;

private:
  hal::u8 driver_channel_count() override
  {
    return 2;
  }

  void driver_frequency(hal::hertz) override
  {
  }

  hal::hertz driver_read_frequency() override
  {
    return 50 * si::hertz;
  }

  void driver_duty_cycle(hal::u8 p_channel,
                         hal::upercent16 p_duty_cycle) override
  {
    single_writes.push_back(p_channel);
    duty_cycles.at(p_channel) = p_duty_cycle.value();
  }
};

void pwm_test()
{
  using namespace boost::ut;

  "channels() covers every output"_test = []() {
    // Setup
    fake_pwm16 pwm;

    // Exercise
    auto const channels = pwm.channels();

    // Verify
    expect(that % 4 == channels.size());
    expect(that % 4 == std::ranges::distance(channels));
  };

  "a channel sets its own output's duty cycle"_test = []() {
    // Setup
    fake_pwm16 pwm;
    auto const channel = pwm.channels()[2];

    // Exercise
    channel.duty_cycle(hal::upercent16(32'768));

    // Verify
    expect(that % 32'768 == pwm.duty_cycles[2]);
    expect(that % 1 == pwm.single_writes.size());
    expect(that % 2 == pwm.single_writes[0]);
  };

  "range-for visits each channel in order"_test = []() {
    // Setup
    fake_pwm16 pwm;
    hal::u16 value = 100;

    // Exercise
    for (auto const channel : pwm.channels().subspan(1, 2)) {
      channel.duty_cycle(hal::upercent16(value));
      value += 100;
    }

    // Verify
    expect(that % 0 == pwm.duty_cycles[0]);
    expect(that % 100 == pwm.duty_cycles[1]);
    expect(that % 200 == pwm.duty_cycles[2]);
    expect(that % 0 == pwm.duty_cycles[3]);
  };

  "an index past the end throws"_test = []() {
    // Setup
    fake_pwm16 pwm;
    auto const channels = pwm.channels().subspan(1, 2);

    // Exercise
    bool threw = false;
    try {
      static_cast<void>(channels[2]);
    } catch (hal::argument_out_of_domain const&) {
      threw = true;
    }

    // Verify
    expect(threw);
    expect(that % 0 == pwm.single_writes.size());
  };

  "slicing past the end gives a shorter view"_test = []() {
    // Setup
    fake_pwm16 pwm;
    auto const channels = pwm.channels();

    // Exercise + Verify
    expect(that % 1 == channels.subspan(3, 5).size());
    expect(that % 0 == channels.subspan(9, 1).size());
    expect(that % 4 == channels.first(10).size());
    expect(that % 2 == channels.last(2).size());
  };

  "last() ends at the last channel"_test = []() {
    // Setup
    fake_pwm16 pwm;

    // Exercise
    pwm.channels().last(1)[0].duty_cycle(hal::upercent16(9));

    // Verify
    expect(that % 9 == pwm.duty_cycles[3]);
  };

  "copies of a channel drive the same output"_test = []() {
    // Setup
    fake_pwm16 pwm;
    hal::pwm16_channel const first = pwm.channels()[1];
    hal::pwm16_channel const copy = first;

    // Exercise
    first.duty_cycle(hal::upercent16(100));
    copy.duty_cycle(hal::upercent16(200));

    // Verify
    expect(that % 200 == pwm.duty_cycles[1]);
  };

  "a channel reports its pwm's frequency"_test = []() {
    // Setup
    fake_pwm16 pwm;

    // Exercise + Verify
    expect(pwm.channels()[3].frequency() == 20'000 * si::hertz);
    expect(pwm.frequency() == 20'000 * si::hertz);
  };

  "frequency() sets every channel's frequency"_test = []() {
    // Setup
    fake_pwm16 pwm;

    // Exercise
    pwm.frequency(1'000 * si::hertz);

    // Verify
    expect(pwm.set_frequency == 1'000 * si::hertz);
  };

  "duty_cycles() writes a view's channels in one batch"_test = []() {
    // Setup
    fake_pwm16 pwm;
    auto const phases = pwm.channels().subspan(1, 3);
    std::array<hal::upercent16, 3> const duty_cycles{ hal::upercent16(10),
                                                      hal::upercent16(20),
                                                      hal::upercent16(30) };

    // Exercise
    phases.duty_cycles(duty_cycles);

    // Verify
    expect(that % 1 == pwm.batches.size());
    expect(that % 1 == pwm.batches[0].first);
    expect(that % 3 == pwm.batches[0].duty_cycles.size());
    expect(that % 0 == pwm.single_writes.size());
    expect(that % 0 == pwm.duty_cycles[0]);
    expect(that % 10 == pwm.duty_cycles[1]);
    expect(that % 20 == pwm.duty_cycles[2]);
    expect(that % 30 == pwm.duty_cycles[3]);
  };

  "the shorter of the view and the duty cycles decides how many"_test = []() {
    // Setup
    fake_pwm16 pwm;
    std::array<hal::upercent16, 4> const duty_cycles{ hal::upercent16(1),
                                                      hal::upercent16(2),
                                                      hal::upercent16(3),
                                                      hal::upercent16(4) };

    // Exercise
    pwm.channels().first(2).duty_cycles(duty_cycles);
    pwm.channels().duty_cycles(std::span(duty_cycles).first(1));

    // Verify
    expect(that % 2 == pwm.batches.size());
    expect(that % 2 == pwm.batches[0].duty_cycles.size());
    expect(that % 1 == pwm.batches[1].duty_cycles.size());
    expect(that % 1 == pwm.duty_cycles[0]);
    expect(that % 2 == pwm.duty_cycles[1]);
    expect(that % 0 == pwm.duty_cycles[2]);
  };

  "an empty view writes nothing"_test = []() {
    // Setup
    fake_pwm16 pwm;

    // Exercise
    pwm.channels().subspan(0, 0).duty_cycles(
      std::array<hal::upercent16, 1>{ hal::upercent16(5) });

    // Verify
    expect(that % 0 == pwm.batches.size());
    expect(that % 0 == pwm.single_writes.size());
  };

  "the default batch write sets channels one at a time"_test = []() {
    // Setup
    plain_pwm16 pwm;
    std::array<hal::upercent16, 2> const duty_cycles{ hal::upercent16(11),
                                                      hal::upercent16(22) };

    // Exercise
    pwm.channels().duty_cycles(duty_cycles);

    // Verify
    expect(that % 2 == pwm.single_writes.size());
    expect(that % 11 == pwm.duty_cycles[0]);
    expect(that % 22 == pwm.duty_cycles[1]);
  };
}
}  // namespace

int main()
{
  pwm_test();
}
