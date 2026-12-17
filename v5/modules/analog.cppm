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

export module hal:analog;

import std;

export import scatter_span;

import :units;

namespace hal::inline v5 {
/**
 * @brief 16-bit Analog to Digital Converter (ADC) hardware abstraction
 * interface.
 *
 * Use this interface for devices and peripherals that can convert analog
 * voltage signals into a digital number.
 *
 * ADC peripheral only know the proportion of a voltage signal relative to a Vss
 * (negative reference) and a Vcc (positive reference) and thus cannot describe
 * the voltage directly.
 *
 * This interface is meant for ADCs of 16-bits and below. Most common ADCs fall
 * into this category.
 */
export class adc16
{
public:
  /**
   * @brief Sample the analog to digital converter and return the result
   *
   * Is guaranteed by the implementing driver to be between 0 and 65535
   * (0xFFFF). The value representing the voltage measured by the ADC from Vss
   * (negative reference) to Vcc (positive reference).
   *
   * For example, if Vss is 0V (gnd) and Vcc is 5V then a value of 32767
   * (0x7FFF) (half of 65535) would mean a measured voltage of 2.5V.
   *
   * In the case where there ADC's resolution is below 16-bits, the
   * implementation is required to perform bit upscaling via bit duplications.
   *
   * For example consider an 8-bit ADC returning a sample of 0x5A. This would be
   * upscaled to 0x5A5A by shifting the value to the MSB of the u16, then
   * duplicating the bits to lower 8-bits. This can be done with any bit width
   * ADC.
   *
   * For a 10-bit ADC the bit pattern in the u16 value would look like the
   * following if we denote each bit of the 10-bit ADC with aX where X is the
   * sampled bit's value.
   *
   * ```
   * u16 content = [ a9 a8 a7 a6 a5 a4 a3 a2 a1 a0 | a9 a8 a7 a6 a5 a4 ]
   *        bits =   15 14 13 12 11 10  9  8  7  6 |  5  4  3  2  1  0
   * ```
   *
   * Using this upscaling method is fast, reduces proportionality distortion and
   * ensures that an ADC sample of 0 results in a u16 value of zero and a
   * sample of all 1s, the maximum adc sample value, will return as 0xFFFF (the
   * maximum value for a u16 integer).
   *
   * @return u16 - the sampled adc value upscaled to u16
   */
  [[nodiscard]] u16 read()
  {
    return driver_read();
  }

protected:
  ~adc16() = default;

private:
  virtual u16 driver_read() = 0;
};

/**
 * @brief 24-bit Analog to Digital Converter (ADC) hardware abstraction
 * interface.
 *
 * Use this interface for devices and peripherals that can convert analog
 * voltage signals into a digital number.
 *
 * ADC peripheral only know the proportion of a voltage signal relative to a Vss
 * (negative reference) and a Vcc (positive reference) and thus cannot describe
 * the voltage directly.
 *
 * This interface is meant for ADCs with precision of 17-bits to 24-bits. This
 * is interface is meant for high precision ADCs
 *
 */
export class adc24
{
public:
  /**
   * @brief Sample the analog to digital converter and return the result
   *
   * Is guaranteed by the implementing driver to be between 0 and 16777215.
   * The value representing the voltage measured by the ADC from Vss (negative
   * reference) to Vcc (positive reference).
   *
   * For example, if Vss is 0V (gnd) and Vcc is 5V then a value of 8388607 (half
   * of 16777215) would mean a measured voltage of 2.5V.
   *
   * See `hal::adc16` for details about how ADCs with precision below 24 are
   * upscaled to match the necessary precision.
   *
   * @return u32 - the sampled adc value upscaled to 24-bits
   */
  [[nodiscard]] u32 read()
  {
    return driver_read();
  }

protected:
  ~adc24() = default;

private:
  virtual u32 driver_read() = 0;
};
/**
 * @brief 16-bit Digital to Analog Converter (DAC) hardware abstraction
 * interface.
 *
 * Use this interface for devices and peripherals that can create arbitrary
 * analog voltages between a defined Vss (negative reference) and Vcc (positive
 * reference) voltage.
 *
 * This interface can represent DAC's with precision 16-bits and below. See the
 * `hal::dac16::write()` API for more details.
 */
export class dac16
{
public:
  /**
   * @brief Set the output voltage of the DAC
   *
   * The output is proportional to the level: 0% is Vss (negative reference)
   * and 100% is Vcc (positive reference). With Vss at 0 V and Vcc at 5 V:
   *
   * ```cpp
   * dac.write(0.25f);                    // 1.25 V
   * dac.write(hal::scale{ 445, 1000 });  // 2.225 V
   * dac.write(hal::upercent16(65'535));  // 5 V, already scaled
   * ```
   *
   * A DAC with fewer than 16 bits sets its output register to the most
   * significant bits of `p_level.value()`.
   *
   * @param p_level - 0% to 100% of the range from Vss to Vcc; see
   * `hal::upercent`
   */
  void write(upercent16 p_level)
  {
    driver_write(p_level);
  }

protected:
  ~dac16() = default;

private:
  virtual void driver_write(upercent16 p_level) = 0;
};

// NOTE: If a dac24, for dac precisions between 17 and 24, is desired by
// developers, we can add that interface in. Not adding it now as to not add
// more unused interfaces.

/**
 * @brief Samples an analog signal at a steady rate, filling a whole buffer
 *
 * Use this when the time between samples matters, such as for recording audio,
 * filtering, or measuring a signal's frequency. For a single reading at a
 * time, use `hal::adc16`.
 *
 * Implementations usually have a timer start each conversion and DMA store the
 * results, so the calling context sleeps on its waiter while the buffer fills.
 *
 * ```cpp
 * using namespace mp_units::si::unit_symbols;
 *
 * std::array<hal::u16, 512> samples{};
 * auto const actual_rate = microphone.rate(16 * kHz);
 * microphone.read({ std::span(samples) });
 * // samples[n] was taken n / actual_rate seconds after samples[0]
 * ```
 */
export class stream_adc16
{
public:
  /**
   * @brief Set how many samples to take per second
   *
   * Stays in effect for every `read()` until it is changed.
   *
   * @param p_rate - the rate to sample at. The hardware may not be able to
   * make it exactly, so it runs at the closest rate it can.
   * @return hertz - the rate the hardware samples at, rounded to a whole
   * number of hertz. An implementation with a fixed rate returns that.
   */
  hertz rate(hertz p_rate)
  {
    return driver_rate(p_rate);
  }

  /**
   * @brief How many samples are taken per second
   *
   * @return hertz - the rate the hardware samples at, rounded to a whole
   * number of hertz
   */
  [[nodiscard]] hertz rate()
  {
    return driver_rate(std::nullopt);
  }

  /**
   * @brief Fill a buffer with evenly spaced samples
   *
   * Blocks the calling context until the buffer is full. The samples are all
   * taken after the call starts. They are evenly spaced across the whole
   * scatter span, including from one chunk to the next. There is no fixed
   * spacing between the last sample of one call and the first of the next.
   *
   * @param p_samples - where the samples go. Each is 0 at Vss (negative
   * reference) and 65,535 at Vcc (positive reference), upscaled the same way
   * as `hal::adc16::read()`. Returns right away if it's empty.
   * @throws hal::io_error - if the hardware lost a sample, so the ones after it
   * would be shifted in time. The contents of the buffer are unspecified.
   */
  void read(mem::scatter_span<u16> p_samples)
  {
    driver_read(p_samples);
  }

protected:
  ~stream_adc16() = default;

private:
  /// Set the rate if `p_rate` has one, and return the rate in effect
  virtual hertz driver_rate(std::optional<hertz> p_rate) = 0;
  virtual void driver_read(mem::scatter_span<u16> p_samples) = 0;
};

/**
 * @brief Plays a whole buffer of voltage levels at a steady rate
 *
 * Use this for audio and other waveforms. To set one voltage and leave it, use
 * `hal::dac16`.
 *
 * Implementations usually have a timer pace the output and DMA supply the
 * levels, so the calling context sleeps on its waiter while the buffer plays.
 *
 * ```cpp
 * using namespace mp_units::si::unit_symbols;
 *
 * speaker.rate(48 * kHz);
 * speaker.write({ std::span(samples) });
 * ```
 */
export class stream_dac16
{
public:
  /**
   * @brief Set how many samples to output per second
   *
   * Stays in effect for every `write()` until it is changed.
   *
   * @param p_rate - the rate to play samples at. The hardware may not be able
   * to make it exactly, so it runs at the closest rate it can.
   * @return hertz - the rate the hardware runs at, rounded to a whole number
   * of hertz. An implementation with a fixed rate returns that.
   */
  hertz rate(hertz p_rate)
  {
    return driver_rate(p_rate);
  }

  /**
   * @brief How many samples are output per second
   *
   * @return hertz - the rate the hardware runs at, rounded to a whole number
   * of hertz
   */
  [[nodiscard]] hertz rate()
  {
    return driver_rate(std::nullopt);
  }

  /**
   * @brief Output each sample in order, one per period of the rate
   *
   * Blocks the calling context until the last sample is on the output. The
   * output holds that level until the next call. Samples are evenly spaced
   * across the whole scatter span, including from one chunk to the next.
   *
   * @param p_samples - the levels to output. 0 is Vss (negative reference) and
   * 65,535 is Vcc (positive reference). A DAC with fewer than 16 bits uses the
   * most significant bits. For signed samples, as in 16-bit WAV files, add
   * 32,768 to each first. Returns right away if it's empty.
   * @throws hal::io_error - if the hardware didn't get a sample in time, so the
   * ones after it were late
   */
  void write(mem::scatter_span<u16 const> p_samples)
  {
    driver_write(p_samples);
  }

protected:
  ~stream_dac16() = default;

private:
  /// Set the rate if `p_rate` has one, and return the rate in effect
  virtual hertz driver_rate(std::optional<hertz> p_rate) = 0;
  virtual void driver_write(mem::scatter_span<u16 const> p_samples) = 0;
};
}  // namespace hal::inline v5
