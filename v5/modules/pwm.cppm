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

export module hal:pwm;

import std;

import :error;
import :lifetime;
import :units;

namespace hal::inline v5 {
/// Kept out of line, so a checked index costs callers a compare and a call
[[noreturn]] void throw_channel_out_of_range(void const* p_instance)
{
  throw argument_out_of_domain(p_instance);
}
}  // namespace hal::inline v5

export namespace hal::inline v5 {
class pwm16;

/**
 * @brief One output of a `hal::pwm16`: a view that sets its duty cycle
 *
 * A channel is a `hal::pwm16` and the number of one of its outputs. Only a
 * `hal::pwm16_channel_view` makes channels, so a channel always names an
 * output that exists. Get one from `hal::pwm16::channels()`.
 *
 * A device driver that drives one output takes a `hal::pwm16_channel` by
 * value. One that drives several consecutive outputs together takes a
 * `hal::pwm16_channel_view`; one that drives outputs that may not be
 * consecutive takes a `hal::pwm16_channel` for each. None of them can change
 * the frequency, which all of a `hal::pwm16`'s channels share: a driver that
 * needs to set it takes the whole `hal::pwm16`.
 *
 * Channels can be copied. Every copy drives the same output, and the last
 * duty cycle written wins: nothing stops two drivers from sharing one.
 *
 * Its layout is part of the ABI, since libraries hold channels by value.
 */
class [[gsl::Pointer(pwm16)]] pwm16_channel
{
public:
  /**
   * @brief Set the duty cycle, from the next period on where the hardware
   * allows
   *
   * ```cpp
   * channel.duty_cycle(0.25f);                   // 25%
   * channel.duty_cycle(hal::scale{ 25, 100 });   // 25%
   * channel.duty_cycle(hal::upercent16(16'384)); // 25%, already scaled
   * ```
   *
   * @param p_duty_cycle - 0% to 100%; see `hal::upercent`
   */
  void duty_cycle(upercent16 p_duty_cycle) const;

  /**
   * @brief The frequency this channel runs at, read from the hardware
   *
   * @return hertz - the frequency, shared by every channel of its `pwm16`
   */
  [[nodiscard]] hertz frequency() const;

private:
  friend class pwm16_channel_view;

  constexpr pwm16_channel(pwm16& p_pwm [[clang::lifetimebound]],
                          u8 p_number) noexcept
    : m_pwm(p_pwm)
    , m_number(p_number)
  {
  }

  ref<pwm16> m_pwm;
  u8 m_number;
};

static_assert(sizeof(pwm16_channel) == (2 * sizeof(void*)),
              "pwm16_channel's layout is part of the ABI");

/**
 * @brief Consecutive outputs of a `hal::pwm16`, as a range of channels
 *
 * A non-owning view, like `std::span`, and sliced like one: `first()`,
 * `last()` and `subspan()`. Its channels are made as they are read, so it
 * holds no memory of its own. It models `std::ranges::view`,
 * `std::ranges::random_access_range`, `std::ranges::sized_range` and
 * `std::ranges::borrowed_range`, so it works with range-for and
 * `std::ranges` algorithms.
 *
 * `duty_cycles()` sets all of its channels with one call to the
 * implementation, which can set them together: in one bus transaction for a
 * chip such as the PCA9685, or in the same period for a timer.
 *
 * Slicing past the end gives a shorter view instead of undefined behavior,
 * and `operator[]` checks its index, so a channel from a view always names an
 * output that exists.
 *
 * Its layout is part of the ABI, since libraries hold views by value.
 */
class [[gsl::Pointer(pwm16)]] pwm16_channel_view
  : public std::ranges::view_interface<pwm16_channel_view>
{
public:
  /// Walks the channels in order, making each as it is read
  class iterator
  {
  public:
    /// Random access, like `std::ranges::iota_view`'s iterator
    using iterator_concept = std::random_access_iterator_tag;
    /// Input only for algorithms from before C++20: it returns channels by
    /// value
    using iterator_category = std::input_iterator_tag;
    /// The channel it reads
    using value_type = pwm16_channel;
    /// The type of the distance between two iterators
    using difference_type = std::ptrdiff_t;

    /// An iterator that refers to no view
    constexpr iterator() = default;

    /// @return pwm16_channel - the channel it points at
    [[nodiscard]] constexpr pwm16_channel operator*() const noexcept
    {
      return make_channel(*m_pwm, m_number);
    }

    /// @return pwm16_channel - the channel `p_offset` after this one
    [[nodiscard]] constexpr pwm16_channel operator[](
      difference_type p_offset) const noexcept
    {
      return *(*this + p_offset);
    }

    /// Move to the next channel
    constexpr iterator& operator++() noexcept
    {
      m_number++;
      return *this;
    }

    /// Move to the next channel, returning where it was
    constexpr iterator operator++(int) noexcept
    {
      auto const copy = *this;
      ++*this;
      return copy;
    }

    /// Move to the previous channel
    constexpr iterator& operator--() noexcept
    {
      m_number--;
      return *this;
    }

    /// Move to the previous channel, returning where it was
    constexpr iterator operator--(int) noexcept
    {
      auto const copy = *this;
      --*this;
      return copy;
    }

    /// Move `p_offset` channels
    constexpr iterator& operator+=(difference_type p_offset) noexcept
    {
      m_number = static_cast<u16>(m_number + p_offset);
      return *this;
    }

    /// Move `p_offset` channels back
    constexpr iterator& operator-=(difference_type p_offset) noexcept
    {
      m_number = static_cast<u16>(m_number - p_offset);
      return *this;
    }

    /// An iterator `p_offset` channels after `p_iterator`
    [[nodiscard]] friend constexpr iterator operator+(
      iterator p_iterator,
      difference_type p_offset) noexcept
    {
      p_iterator += p_offset;
      return p_iterator;
    }

    /// An iterator `p_offset` channels after `p_iterator`
    [[nodiscard]] friend constexpr iterator operator+(
      difference_type p_offset,
      iterator p_iterator) noexcept
    {
      p_iterator += p_offset;
      return p_iterator;
    }

    /// An iterator `p_offset` channels before `p_iterator`
    [[nodiscard]] friend constexpr iterator operator-(
      iterator p_iterator,
      difference_type p_offset) noexcept
    {
      p_iterator -= p_offset;
      return p_iterator;
    }

    /// The number of channels from `p_right` to `p_left`
    [[nodiscard]] friend constexpr difference_type operator-(
      iterator const& p_left,
      iterator const& p_right) noexcept
    {
      return static_cast<difference_type>(p_left.m_number) -
             static_cast<difference_type>(p_right.m_number);
    }

    /// Iterators of one view are equal at the same channel
    [[nodiscard]] friend constexpr bool operator==(
      iterator const& p_left,
      iterator const& p_right) noexcept
    {
      return p_left.m_number == p_right.m_number;
    }

    /// Iterators of one view order by channel
    [[nodiscard]] friend constexpr std::strong_ordering operator<=>(
      iterator const& p_left,
      iterator const& p_right) noexcept
    {
      return p_left.m_number <=> p_right.m_number;
    }

  private:
    friend class pwm16_channel_view;

    constexpr iterator(pwm16* p_pwm, u16 p_number) noexcept
      : m_pwm(p_pwm)
      , m_number(p_number)
    {
    }

    pwm16* m_pwm = nullptr;
    u16 m_number = 0;
  };

  /// @return iterator - at the first channel
  [[nodiscard]] constexpr iterator begin(this pwm16_channel_view p_self
                                         [[clang::lifetimebound]]) noexcept
  {
    return { &*p_self.m_pwm, p_self.m_first };
  }

  /// @return iterator - just past the last channel
  [[nodiscard]] constexpr iterator end(this pwm16_channel_view p_self
                                       [[clang::lifetimebound]]) noexcept
  {
    return { &*p_self.m_pwm,
             static_cast<u16>(p_self.m_first + p_self.m_count) };
  }

  /// @return std::size_t - the number of channels
  [[nodiscard]] constexpr std::size_t size() const noexcept
  {
    return m_count;
  }

  /**
   * @brief One channel of the view
   *
   * @param p_index - 0 for the view's first channel
   * @return pwm16_channel - the channel
   * @throws hal::argument_out_of_domain - if `p_index` is `size()` or more
   */
  [[nodiscard]] pwm16_channel operator[](this pwm16_channel_view p_self
                                         [[clang::lifetimebound]],
                                         std::size_t p_index)
  {
    if (p_index >= p_self.m_count) {
      throw_channel_out_of_range(&*p_self.m_pwm);
    }
    return make_channel(*p_self.m_pwm,
                        static_cast<u16>(p_self.m_first + p_index));
  }

  /**
   * @brief The first `p_count` channels, or all of them if there are fewer
   *
   * @param p_count - how many
   * @return pwm16_channel_view - the channels
   */
  [[nodiscard]] constexpr pwm16_channel_view first(
    this pwm16_channel_view p_self [[clang::lifetimebound]],
    std::size_t p_count) noexcept
  {
    return p_self.subspan(0, p_count);
  }

  /**
   * @brief The last `p_count` channels, or all of them if there are fewer
   *
   * @param p_count - how many
   * @return pwm16_channel_view - the channels
   */
  [[nodiscard]] constexpr pwm16_channel_view last(this pwm16_channel_view p_self
                                                  [[clang::lifetimebound]],
                                                  std::size_t p_count) noexcept
  {
    auto const count = std::min<std::size_t>(p_count, p_self.m_count);
    return p_self.subspan(p_self.m_count - count, count);
  }

  /**
   * @brief `p_count` channels from `p_offset`, cut off at the end
   *
   * An offset past the end gives an empty view.
   *
   * @param p_offset - the index of the first channel
   * @param p_count - how many
   * @return pwm16_channel_view - the channels
   */
  [[nodiscard]] constexpr pwm16_channel_view subspan(
    this pwm16_channel_view p_self [[clang::lifetimebound]],
    std::size_t p_offset,
    std::size_t p_count) noexcept
  {
    auto const offset = std::min<std::size_t>(p_offset, p_self.m_count);
    auto const count = std::min<std::size_t>(p_count, p_self.m_count - offset);
    return { *p_self.m_pwm,
             { .first = static_cast<u8>(p_self.m_first + offset),
               .count = static_cast<u8>(count) } };
  }

  /**
   * @brief Set the channels' duty cycles together
   *
   * Channel `n` gets duty cycle `n`; if one is longer, its extra entries are
   * left out. One call to the implementation sets them all.
   *
   * ```cpp
   * phases.duty_cycles(std::array<hal::upercent16, 3>{ a, b, c });
   * ```
   *
   * @param p_duty_cycles - a duty cycle for each channel
   */
  void duty_cycles(std::span<upercent16 const> p_duty_cycles) const;

private:
  /// @cond INTERNAL
  friend class pwm16;

  /// Which channels a view covers
  struct channel_range
  {
    u8 first;
    u8 count;
  };

  constexpr pwm16_channel_view(pwm16& p_pwm [[clang::lifetimebound]],
                               channel_range p_range) noexcept
    : m_pwm(p_pwm)
    , m_first(p_range.first)
    , m_count(p_range.count)
  {
  }

  static constexpr pwm16_channel make_channel(pwm16& p_pwm,
                                              u16 p_number) noexcept
  {
    return { p_pwm, static_cast<u8>(p_number) };
  }

  ref<pwm16> m_pwm;
  u8 m_first;
  u8 m_count;
  /// @endcond
};

static_assert(sizeof(pwm16_channel_view) == (2 * sizeof(void*)),
              "pwm16_channel_view's layout is part of the ABI");

/**
 * @brief Pulse Width Modulation (PWM) hardware abstraction: a group of
 * outputs that share one frequency
 *
 * ```text
 *     ____________________       _
 *    |                    |     |
 *   _|                    |_____|
 *    ^                    ^     ^
 *    |<------ high ------>|<low>|
 *
 *    HIGH Duration = 20 segments
 *    LOW Duration =  5 segments
 *    Duty Cycle = 20 / (20 + 5) = 80%
 *
 *    If each segment is 1us then the period is 25us
 *    Thus frequency is (1 / 25us) = 40kHz
 * ```
 *
 * The outputs are `hal::pwm16_channel`s, from `channels()`. Most PWM
 * hardware has several outputs that share a frequency, so this one
 * interface covers a single output too: an implementation with one output
 * has one channel.
 */
class pwm16
{
public:
  /**
   * @brief This PWM's outputs, in order: channel `n` is output `n`
   *
   * @return pwm16_channel_view - every channel. It refers to this object and
   * must not outlive it.
   */
  [[nodiscard]] pwm16_channel_view channels() [[clang::lifetimebound]]
  {
    return { *this, { .first = 0, .count = driver_channel_count() } };
  }

  /**
   * @brief Set the frequency of every channel
   *
   * The hardware may not be able to make `p_frequency` exactly; it makes the
   * closest it can. `frequency()` reports what it made.
   *
   * Each channel keeps its duty cycle, up to the precision the new frequency
   * allows.
   *
   * @param p_frequency - the frequency to run at
   */
  void frequency(hertz p_frequency)
  {
    driver_frequency(p_frequency);
  }

  /**
   * @brief The frequency every channel runs at, read from the hardware
   *
   * Derived from the hardware's settings, not from a stored request, so it is
   * what the outputs actually run at, apart from jitter in the hardware's own
   * clock.
   *
   * @return hertz - the frequency
   */
  [[nodiscard]] hertz frequency()
  {
    return driver_frequency();
  }

protected:
  ~pwm16() = default;

private:
  friend class pwm16_channel;
  friend class pwm16_channel_view;

  /// The number of outputs. It never changes for the life of the object.
  virtual u8 driver_channel_count() = 0;
  virtual void driver_frequency(hertz p_frequency) = 0;
  virtual hertz driver_frequency() = 0;
  /// `p_channel` is always less than `driver_channel_count()`
  virtual void driver_duty_cycle(u8 p_channel, upercent16 p_duty_cycle) = 0;
  /**
   * @brief Set consecutive channels, `p_first` onward
   *
   * Every channel is less than `driver_channel_count()`. Override it when the
   * hardware can set them together; by default it sets them one at a time.
   * Each `upercent16` is exactly one `u16` in the processor's byte order, so
   * the span can go to DMA as `u16`s; a bus device formats its own bytes.
   */
  virtual void driver_duty_cycles(u8 p_first,
                                  std::span<upercent16 const> p_duty_cycles)
  {
    for (std::size_t index = 0; index < p_duty_cycles.size(); index++) {
      driver_duty_cycle(static_cast<u8>(p_first + index), p_duty_cycles[index]);
    }
  }
};

inline void pwm16_channel::duty_cycle(upercent16 p_duty_cycle) const
{
  m_pwm->driver_duty_cycle(m_number, p_duty_cycle);
}

inline hertz pwm16_channel::frequency() const
{
  return m_pwm->driver_frequency();
}

inline void pwm16_channel_view::duty_cycles(
  std::span<upercent16 const> p_duty_cycles) const
{
  auto const count = std::min<std::size_t>(p_duty_cycles.size(), m_count);
  if (count == 0) {
    return;
  }
  m_pwm->driver_duty_cycles(m_first, p_duty_cycles.first(count));
}
}  // namespace hal::inline v5

/// @cond INTERNAL

template<>
inline constexpr bool
  std::ranges::enable_borrowed_range<hal::pwm16_channel_view> = true;

static_assert(std::ranges::view<hal::pwm16_channel_view>);
static_assert(std::ranges::random_access_range<hal::pwm16_channel_view>);
static_assert(std::ranges::sized_range<hal::pwm16_channel_view>);
static_assert(std::ranges::borrowed_range<hal::pwm16_channel_view>);

/// @endcond
