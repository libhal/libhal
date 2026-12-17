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

import :functional;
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
 * @brief Samples an analog signal at a steady rate, filling whole blocks
 *
 * Use this when time between samples matters, such as for recording audio,
 * filtering, or measuring current over time precisely. For one or a few
 * readings at a time, use `hal::adc16`.
 *
 * # Samples
 *
 * Each sample goes from 0 at Vss (negative reference) to 65,535 at Vcc
 * (positive reference). Samples from an ADC with fewer than 16 bits are left
 * justified: the result is in the most significant bits of the `u16`, and the
 * bits below it can hold anything. Many ADCs can do this in hardware, so the
 * samples need no work from the CPU.
 *
 * The samples can go straight to a `hal::stream_dac16` running at the same
 * rate, even if it has a different number of bits. Both put the most
 * significant bits first, so nothing has to be converted. The output is only as
 * precise as the one with fewer bits.
 *
 * This interface is for ADCs of 8 to 16 bits, so the highest sample an ADC can
 * give is always at least 0xFF00, which is within 0.4% of 65,535. For a 12-bit
 * ADC, it is at least 0xFFF0.
 *
 * The same voltage can read slightly differently through `hal::adc16`, which
 * fills in the lower bits. The difference is less than one step of the ADC.
 *
 * # Blocks
 *
 * `read()` fills one block. `read_blocks()` fills one after another, with no
 * gap between them. It gets them from a "supplier", which is a lambda or an
 * object that implements `block_supplier`. Each time a block is full,
 * `read_blocks()` passes it to the supplier, and the supplier returns another
 * one to fill. An empty block ends the stream.
 *
 * The next block is already filling by then. If it is full before the supplier
 * returns another one, `read_blocks()` throws `hal::io_error`.
 *
 * With threads, let the supplier hand the full block to another thread, and
 * return one that thread is done with. This takes at least three blocks:
 *
 * ```cpp
 * // Queues that the application provides. free_blocks starts with every block.
 * sensor.read_blocks([&](std::span<hal::u16> p_filled) -> std::span<hal::u16> {
 *   if (not p_filled.empty()) {    // empty for the first two calls
 *     full_blocks.push(p_filled);  // another thread works on it
 *   }
 *   if (finished) {
 *     return {};
 *   }
 *   return free_blocks.pop();      // waits for that thread to return one
 * });
 * ```
 *
 * Without threads, work on the full block in the supplier, and then return it
 * or another one. Two blocks are enough for this.
 *
 * # Threads
 *
 * A stream object isn't thread safe. Calling any of its functions while another
 * thread is using it is undefined behavior.
 *
 * # Requirements for implementations
 *
 * 1. The constructor takes the starting rate. After that, `rate(hertz)` picks
 *    the closest rate the hardware can make.
 * 2. Get two blocks from the supplier before starting. If the first is empty,
 *    do nothing. If the second is empty, the first is the only one.
 * 3. Store the upcoming block. When a block is full, the interrupt that
 *    reports it starts the upcoming one right away, and then wakes the calling
 *    context to ask for the block after that.
 * 4. Call the supplier only from the calling context, never from an
 *    interrupt.
 * 5. Pass every full block back once, in order.
 * 6. If there is no upcoming block when one is full, the interrupt stops the
 *    stream and wakes the calling context. If the supplier then returns an
 *    empty block, the stream ended as planned. If it returns any other block,
 *    it was late, so the calling context throws `hal::io_error`.
 * 7. Throw `hal::device_or_resource_busy` if `rate(hertz)` or another read is
 *    called during a stream, which the supplier can do.
 * 8. Have the hardware put each result in the most significant bits if it can.
 *    Shift each sample only if it can't, and leave the bits below as they are.
 * 9. Only offer resolutions of 8 to 16 bits.
 */
export class stream_adc16
{
public:
  /// Takes the blocks that are full, and gives the ones to fill next
  class block_supplier
  {
  public:
    /**
     * @brief Take a full block, and give the next one to fill
     *
     * Runs in the context that called `read_blocks()`, so it may block and it
     * may throw. The upcoming block fills in the meantime, so this has that
     * long to return.
     *
     * @param p_filled - the oldest block that is full. It is the caller's
     * again. Empty for the first two calls, when no block is full yet.
     * @return std::span<u16> - the block to fill after the upcoming one. It
     * must stay valid until it is passed back, or until `read_blocks()` ends.
     * Return an empty block to end the stream. The blocks given before that
     * are still filled and passed back, and what those calls return is
     * ignored.
     */
    virtual std::span<u16> next(std::span<u16> p_filled) = 0;

  protected:
    ~block_supplier() = default;
  };

  /**
   * @brief Set how many samples to take per second
   *
   * The hardware may not be able to generate `p_rate` exactly, so it runs at
   * the closest rate it can. `rate()` reports the actual sampling rate. An
   * implementation with a fixed rate ignores this and always returns its fixed
   * rate via `rate()`.
   *
   * @param p_rate - the rate to sample at
   * @throws hal::device_or_resource_busy - if the supplier calls this during a
   * stream. To prevent this, end the stream first.
   */
  void rate(hertz p_rate)
  {
    driver_rate(p_rate);
  }

  /**
   * @brief How many samples are taken per second
   *
   * @return hertz - the rate the hardware samples at, rounded to a whole
   * number of hertz
   */
  [[nodiscard]] hertz rate()
  {
    return driver_rate();
  }

  /**
   * @brief Fill blocks one after another, with no gap between them
   *
   * Blocks the calling context until the stream ends. Samples are evenly
   * spaced, including from one block to the next.
   *
   * @param p_supplier - takes the full blocks and gives the ones to fill. The
   * supplier is not lifetime bound to this driver because this reference is
   * required to only be used during the call.
   * @throws hal::io_error - if the supplier was too late with a block, or the
   * hardware lost a sample. The contents of the blocks that weren't passed
   * back are unspecified.
   * @throws hal::device_or_resource_busy - if the supplier calls this during a
   * stream
   */
  void read_blocks(block_supplier& p_supplier)
  {
    driver_read_blocks(p_supplier);
  }

  /**
   * @brief Fill blocks one after another, with a lambda as the supplier
   *
   * @param p_next - called like `block_supplier::next()`. Exceptions it throws
   * end the stream and pass through.
   * @throws hal::io_error - as for the other `read_blocks()`
   * @throws hal::device_or_resource_busy - as for the other `read_blocks()`
   */
  template<callable<std::span<u16>(std::span<u16>)> Next>
  void read_blocks(Next&& p_next)
  {
    class lambda_supplier final : public block_supplier
    {
    public:
      explicit lambda_supplier(std::remove_reference_t<Next>& p_next)
        : m_next(&p_next)
      {
      }

      std::span<u16> next(std::span<u16> p_filled) override
      {
        return (*m_next)(p_filled);
      }

    private:
      std::remove_reference_t<Next>* m_next;
    };

    lambda_supplier supplier(p_next);
    driver_read_blocks(supplier);
  }

  /**
   * @brief Fill one block
   *
   * Blocks the calling context until it is full. The samples are all taken
   * after the call starts. Two calls in a row leave a gap between them; use
   * `read_blocks()` to avoid that.
   *
   * @param p_samples - where the samples go. Returns right away if it's empty.
   * @throws hal::io_error - if the hardware lost a sample
   */
  void read(std::span<u16> p_samples)
  {
    read_blocks([&p_samples](std::span<u16>) {
      return std::exchange(p_samples, std::span<u16>{});
    });
  }

protected:
  ~stream_adc16() = default;

private:
  virtual void driver_rate(hertz p_rate) = 0;
  virtual hertz driver_rate() = 0;
  virtual void driver_read_blocks(block_supplier& p_supplier) = 0;
};

/**
 * @brief Outputs whole blocks of voltage levels at a steady rate
 *
 * Use this for audio and other waveforms. To set one voltage and leave it, use
 * `hal::dac16`.
 *
 * Each sample is 0 for Vss (negative reference) and 65,535 for Vcc (positive
 * reference). A DAC with fewer than 16 bits uses the most significant bits. For
 * signed samples, as in 16-bit WAV files, add 32,768 to each first.
 *
 * # Blocks
 *
 * `write()` outputs one block. `write_blocks()` outputs one after another, with
 * no gap between them. It gets them from a "supplier", which is a lambda or an
 * object that implements `block_supplier`. Each time a block is finished,
 * `write_blocks()` passes it back to the supplier, and the supplier returns
 * another one to output. An empty block ends the stream.
 *
 * The next block is already being output by then. If it is finished before the
 * supplier returns another one, `write_blocks()` throws `hal::io_error`.
 *
 * With threads, let another thread prepare the blocks, and let the supplier
 * only pass them on. This takes at least three blocks:
 *
 * ```cpp
 * // A queue and a semaphore that the application provides. The other thread
 * // pushes an empty block after the last one.
 * bool finished = false;
 * speaker.write_blocks(
 *   [&](std::span<hal::u16 const> p_finished) -> std::span<hal::u16 const> {
 *     if (not p_finished.empty()) {  // empty for the first two calls
 *       free_blocks.release();       // the other thread can reuse it
 *     }
 *     if (finished) {
 *       return {};
 *     }
 *     auto const next = ready_blocks.pop();
 *     finished = next.empty();
 *     return next;
 *   });
 * ```
 *
 * Counting the free blocks is enough, because they finish in the order they
 * were given.
 *
 * Without threads, prepare the next block in the supplier. Two blocks are
 * enough for this.
 *
 * # The output holds its last level
 *
 * When a stream ends, for whatever reason, the output stays at the last level
 * that was written. The driver can't choose a better one, because the safe
 * level depends on what is connected: the middle is silence for audio, but
 * half power for a heater.
 *
 * A level that stays high can damage some loads. For example, it can overheat a
 * speaker with no blocking capacitor, or a motor coil. So finish a stream at a
 * level that is safe to hold, and go to one after catching an exception. If a
 * program that hangs could cause harm, use a watchdog and a hardware cutoff
 * too, such as an amplifier's mute pin.
 *
 * # Threads
 *
 * A stream object isn't thread safe. Calling any of its functions while another
 * thread is using it is undefined behavior.
 *
 * # Requirements for implementations
 *
 * 1. The constructor takes the starting rate. After that, `rate(hertz)` picks
 *    the closest rate the hardware can make.
 * 2. Get two blocks from the supplier before starting. If the first is empty,
 *    do nothing. If the second is empty, the first is the only one.
 * 3. Store the upcoming block. When a block is finished, the interrupt that
 *    reports it starts the upcoming one right away, and then wakes the calling
 *    context to ask for the block after that.
 * 4. Call the supplier only from the calling context, never from an
 *    interrupt.
 * 5. Pass every finished block back once, in order.
 * 6. If there is no upcoming block when one is finished, the interrupt stops
 *    the stream and wakes the calling context. If the supplier then returns an
 *    empty block, the stream ended as planned. If it returns any other block,
 *    it was late, so the calling context throws `hal::io_error`.
 * 7. Throw `hal::device_or_resource_busy` if `rate(hertz)` or another write is
 *    called during a stream, which the supplier can do.
 * 8. Hold the last level whenever the stream stops, and never repeat a block.
 */
export class stream_dac16
{
public:
  /// Takes back the blocks that are finished, and gives the ones to output next
  class block_supplier
  {
  public:
    /**
     * @brief Take back a finished block, and give the next one to output
     *
     * Runs in the context that called `write_blocks()`, so it may block and it
     * may throw. The upcoming block is output in the meantime, so this has
     * that long to return.
     *
     * @param p_finished - the oldest block that is finished. It can be changed
     * again. Empty for the first two calls, when no block is finished yet.
     * @return std::span<u16 const> - the block to output after the upcoming
     * one. It must stay valid and unchanged until it is passed back, or until
     * `write_blocks()` ends. Return an empty block to end the stream. The
     * blocks given before that are still output and passed back, and what
     * those calls return is ignored.
     */
    virtual std::span<u16 const> next(std::span<u16 const> p_finished) = 0;

  protected:
    ~block_supplier() = default;
  };

  /**
   * @brief Set how many samples to output per second
   *
   * The hardware may not be able to generate `p_rate` exactly, so it runs at
   * the closest rate it can. `rate()` reports the actual output rate. An
   * implementation with a fixed rate ignores this and always returns its fixed
   * rate via `rate()`.
   *
   * @param p_rate - the rate to output samples at
   * @throws hal::device_or_resource_busy - if the supplier calls this during a
   * stream. To prevent this, end the stream first.
   */
  void rate(hertz p_rate)
  {
    driver_rate(p_rate);
  }

  /**
   * @brief How many samples are output per second
   *
   * @return hertz - the rate the hardware runs at, rounded to a whole number
   * of hertz
   */
  [[nodiscard]] hertz rate()
  {
    return driver_rate();
  }

  /**
   * @brief Output blocks one after another, with no gap between them
   *
   * Blocks the calling context until the last sample is on the output. Samples
   * are evenly spaced, including from one block to the next.
   *
   * @param p_supplier - gives the blocks to output, and takes them back. The
   * supplier is not lifetime bound to this driver because this reference is
   * required to only be used during the call.
   * @throws hal::io_error - if the supplier was too late with a block, or the
   * hardware didn't get a sample in time. The output holds its last level.
   * @throws hal::device_or_resource_busy - if the supplier calls this during a
   * stream
   */
  void write_blocks(block_supplier& p_supplier)
  {
    driver_write_blocks(p_supplier);
  }

  /**
   * @brief Output blocks one after another, with a lambda as the supplier
   *
   * @param p_next - called like `block_supplier::next()`. Exceptions it throws
   * end the stream and pass through.
   * @throws hal::io_error - as for the other `write_blocks()`
   * @throws hal::device_or_resource_busy - as for the other `write_blocks()`
   */
  template<callable<std::span<u16 const>(std::span<u16 const>)> Next>
  void write_blocks(Next&& p_next)
  {
    class lambda_supplier final : public block_supplier
    {
    public:
      explicit lambda_supplier(std::remove_reference_t<Next>& p_next)
        : m_next(&p_next)
      {
      }

      std::span<u16 const> next(std::span<u16 const> p_finished) override
      {
        return (*m_next)(p_finished);
      }

    private:
      std::remove_reference_t<Next>* m_next;
    };

    lambda_supplier supplier(p_next);
    driver_write_blocks(supplier);
  }

  /**
   * @brief Output one block
   *
   * Blocks the calling context until the last sample is on the output. Two
   * calls in a row leave a gap between them; use `write_blocks()` to avoid
   * that.
   *
   * @param p_samples - the levels to output. Returns right away if it's empty.
   * @throws hal::io_error - if the hardware didn't get a sample in time
   */
  void write(std::span<u16 const> p_samples)
  {
    write_blocks([&p_samples](std::span<u16 const>) {
      return std::exchange(p_samples, std::span<u16 const>{});
    });
  }

protected:
  ~stream_dac16() = default;

private:
  virtual void driver_rate(hertz p_rate) = 0;
  virtual hertz driver_rate() = 0;
  virtual void driver_write_blocks(block_supplier& p_supplier) = 0;
};
}  // namespace hal::inline v5
