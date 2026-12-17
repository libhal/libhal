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
  static constexpr hal::u32 clock = 1'000'000;

  void driver_rate(hal::hertz p_rate) override
  {
    m_divider = clock / p_rate.numerical_value_in(hal::hertz::unit);
  }

  hal::hertz driver_rate() override
  {
    return (clock / m_divider) * hal::hertz::unit;
  }

  void driver_read_blocks(block_supplier& p_supplier) override
  {
    auto filling = p_supplier.next({});
    auto upcoming = filling.empty() ? filling : p_supplier.next({});
    while (not filling.empty()) {
      for (auto& sample : filling) {
        m_last++;
        sample = m_last;
      }
      auto const next = p_supplier.next(filling);
      filling = upcoming;
      upcoming = upcoming.empty() ? upcoming : next;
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
    test.rate(44'100 * hal::hertz::unit);

    // Verify
    expect((1'000 * hal::hertz::unit) == initial);
    // 1 MHz / 22
    expect((45'454 * hal::hertz::unit) == test.rate());
  };

  "read() fills one block"_test = []() {
    // Setup
    test_stream_adc16 test;
    std::array<hal::u16, 3> samples{};

    // Exercise
    test.read(samples);
    test.read({});

    // Verify
    expect(samples == std::array<hal::u16, 3>{ 1, 2, 3 });
  };

  "read_blocks() passes every block back, in order"_test = []() {
    // Setup
    test_stream_adc16 test;
    std::array<std::array<hal::u16, 2>, 2> blocks{};
    hal::usize given = 0;
    std::vector<hal::u16> samples{};
    std::vector<hal::usize> filled_sizes{};

    // Exercise
    test.read_blocks([&](std::span<hal::u16> p_filled) -> std::span<hal::u16> {
      filled_sizes.push_back(p_filled.size());
      samples.append_range(p_filled);
      if (given == 3) {
        return {};
      }
      auto const block = std::span(blocks[given % blocks.size()]);
      given++;
      return block;
    });

    // Verify
    expect(samples == std::vector<hal::u16>{ 1, 2, 3, 4, 5, 6 });
    expect(filled_sizes == std::vector<hal::usize>{ 0, 0, 2, 2, 2 });
  };
}

/// Keeps the samples it was given. Its rate can't change.
class test_stream_dac16 final : public hal::stream_dac16
{
public:
  std::vector<hal::u16> written{};

private:
  void driver_rate(hal::hertz) override
  {
  }

  hal::hertz driver_rate() override
  {
    return 48'000 * hal::hertz::unit;
  }

  void driver_write_blocks(block_supplier& p_supplier) override
  {
    auto writing = p_supplier.next({});
    auto upcoming = writing.empty() ? writing : p_supplier.next({});
    while (not writing.empty()) {
      written.append_range(writing);
      auto const next = p_supplier.next(writing);
      writing = upcoming;
      upcoming = upcoming.empty() ? upcoming : next;
    }
  }
};

/// Gives the same two blocks once each, and counts the ones it gets back
class test_supplier final : public hal::stream_dac16::block_supplier
{
public:
  std::span<hal::u16 const> next(std::span<hal::u16 const> p_finished) override
  {
    if (not p_finished.empty()) {
      finished++;
    }
    if (m_given == m_blocks.size()) {
      return {};
    }
    auto const& block = m_blocks[m_given];
    m_given++;
    return block;
  }

  int finished = 0;

private:
  std::array<std::array<hal::u16, 2>, 2> m_blocks{ { { 0, 0x8000 },
                                                     { 0xFFFF, 0x8000 } } };
  hal::usize m_given = 0;
};

void stream_dac16_test()
{
  using namespace boost::ut;

  "rate() reports a fixed rate"_test = []() {
    // Setup
    test_stream_dac16 test;

    // Exercise
    test.rate(44'100 * hal::hertz::unit);

    // Verify
    expect((48'000 * hal::hertz::unit) == test.rate());
  };

  "write() outputs one block"_test = []() {
    // Setup
    test_stream_dac16 test;
    std::array<hal::u16, 3> const samples{ 0, 0x8000, 0xFFFF };

    // Exercise
    test.write(samples);
    test.write({});

    // Verify
    expect(test.written == std::vector<hal::u16>{ 0, 0x8000, 0xFFFF });
  };

  "write_blocks() takes a supplier object"_test = []() {
    // Setup
    test_stream_dac16 test;
    test_supplier supplier;

    // Exercise
    test.write_blocks(supplier);

    // Verify
    expect(test.written == std::vector<hal::u16>{ 0, 0x8000, 0xFFFF, 0x8000 });
    expect(that % 2 == supplier.finished);
  };

  "write_blocks() passes a lambda's exception through"_test = []() {
    // Setup
    test_stream_dac16 test;

    // Exercise
    // Verify
    expect(throws<hal::not_connected>([&test]() {
      test.write_blocks(
        [&test](std::span<hal::u16 const>) -> std::span<hal::u16 const> {
          throw hal::not_connected(&test);
        });
    }));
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
