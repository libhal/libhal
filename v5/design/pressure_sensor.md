# Why `hal::pressure_sensor` works the way it does

*December 2026, for libhal v5*

This document explains the choices behind libhal's pressure sensor interface: what we decided, what we decided against, and the sensors we looked at. Read it if you're writing a pressure driver, designing a similar interface, or wondering why something you expected is missing.

The whole interface is one function:

```cpp
class pressure_sensor
{
public:
  [[nodiscard]] micropascals read();
};
```

| Question | Decision |
| --- | --- |
| What is the pressure measured from? | A vacuum, always (absolute pressure) |
| What about gauge, differential and high-precision vacuum sensors? | They get their own interfaces |
| What does `read()` return? | Whole micropascals (µPa) in a 64-bit integer |
| Can `read()` wait? | Yes, for one measurement. The driver documents the longest wait |
| Can it stream samples? | No. That would be a separate interface |

An interface is hard to change once drivers and applications depend on it. So before settling these, we surveyed 43 pressure sensor products, from barometer chips to a transducer for 15,000 bar. The [full tables](#appendix-the-sensors-we-looked-at) are at the end.

## The idea behind all of it

**If a function takes a `pressure_sensor`, every `pressure_sensor` should work there.** That is the point of a hardware interface: you can swap a BMP390 for an LPS22DF and nothing else changes.

It only holds if the interface promises something exact. Each time it stretches to fit an unusual device ("the value may be relative", "the value may depend on the gas"), every application has to handle that case, including the ones that will never see such a device.

So when a device doesn't fit, we don't stretch the interface. We make a new one for that kind of device. Adding an interface later breaks nobody. Narrowing one that people already use breaks everybody.

## Absolute pressure only

A pressure is always measured from something, and there are three common choices:

| Kind | Measured from | In open air at sea level | Used for |
| --- | --- | --- | --- |
| Absolute | a vacuum | about 101,325 Pa | weather, altitude, depth |
| Gauge | the air around the sensor | 0 Pa | tires, tanks, pumps |
| Differential | a second port on the sensor | 0 Pa | air flow, clogged filters |

All three report pascals, so the unit can't tell them apart. If one interface covered them all, you could hand a gauge sensor to code that calculates altitude. It would compile and run. In open air it would read about 0 Pa, which that code would take for the edge of space.

`pressure_sensor` therefore means absolute pressure, and that mistake doesn't compile. Gauge and differential sensors can have interfaces of their own when a driver needs them. Micropascals would suit them too: the finest step we found was 1/1200 Pa, or 833 µPa.

**Why not leave it to the driver's documentation?** `hal::distance_sensor` does that for relative and absolute distances, because choosing the right kind of sensor is an application design decision. Pressure is different because the kinds don't measure the same thing. No amount of care in the application turns a gauge reading into an absolute one without a second sensor.

## High-precision vacuum gauges get their own interface

Vacuum gauges measure what is left after a pump has removed most of the air. (The name is confusing: a vacuum *gauge* is an instrument, and it reports absolute pressure, not gauge pressure.) There are two groups, and they get different answers.

**Capacitance manometers fit.** They measure the force on a thin diaphragm, so they behave like any other absolute sensor. The most sensitive one we found resolves 13.3 µPa, which is still 13 counts.

**Pirani and ionization gauges don't fit.** They work out the pressure from how the remaining gas carries heat or how easily it ionizes. That causes three problems:

1. **The reading depends on the gas.** One manual lists correction factors from 0.28 to 5.93. The number isn't a pressure until you know which gas it is.
2. **The span is too wide for a fixed step.** One gauge covers 12 powers of ten, from 5 × 10⁻⁸ Pa up to air pressure. A step fine enough for the bottom is absurdly small at the top. A floating-point value suits these better.
3. **They have states an application must know about,** such as whether the filament is on.

This is the idea from the start of this document at work. These gauges do report absolute pressure, and we could have picked a finer unit, added a gas setting and added a filament state. Every barometer driver would then carry features it can't use. A separate interface serves both kinds of device better.

## Whole micropascals in a 64-bit integer

### What the unit has to cover

- **The top:** the highest pressure we found on a finished sensor is 1.5 × 10⁹ Pa (15,000 bar).
- **The bottom:** leaving vacuum gauges aside, the finest fixed step on an absolute sensor is 1/256 Pa (3,906 µPa), from the BMP280.

A 32-bit integer can't cover both. Counting in steps of 1/256 Pa, a signed one runs out at 84 bar.

libhal's sensor interfaces return integers because many microcontrollers have no floating-point hardware. On an STM32F103, typical sensor math on 64-bit integers took about 2 to 5 times fewer cycles than on software floats. An integer's step is also the same size everywhere, while a float's grows with the value.

### Why micropascals

A 64-bit count of micropascals reaches 9.2 × 10¹² Pa, about 6,100 times the highest sensor. At the other end, one micropascal is far smaller than anything these sensors can detect. The quietest chip we found has 0.08 Pa of noise, which is 80,000 µPa. For a sense of scale, 0.08 Pa is the change in air pressure over about 7 mm of height, and 1 µPa is the change over less than a tenth of a micrometer.

It also matches libhal's other sensors, which report microvolts, microamperes and micrometers.

### Why not nanopascals?

This was the closest call. libhal reports temperature in *nano*kelvin, and nanopascals would still cover every finished sensor we found, with 6 times to spare. We decided against them for three reasons:

- **They'd make few sensors exact.** Nanokelvin makes the common steps of temperature sensors come out as whole numbers. For pressure, only two more step sizes would become whole: the BMP280's, and one mode of ST's water-resistant sensors. ST's most common step (25/1024 Pa) isn't whole in either unit.
- **They leave less room for math.** Adding up sea-level readings at 100 Hz overflows after about 15 minutes in nanopascals, and after about 10 days in micropascals.
- **They don't rescue the vacuum gauges.** The lowest reading we found is 2 × 10⁻¹⁰ Pa, which rounds to zero in nanopascals too.

**The best argument for nanopascals** is that a unit can't be made finer later. We accept that. The part of a micropascal that gets rounded away is at most 1/160,000 of the noise of the quietest chip.

## `read()` can wait

Many pressure sensors sleep until they're asked for a measurement. The time it takes depends on the sensor and its settings, because averaging more samples gives a quieter result:

| Situation | Time |
| --- | --- |
| Fastest settings on a chip | 0.5 to 6 ms |
| Highest-quality settings, typically | 8 to 100 ms |
| Longest on any chip (MPL3115A2) | 512 ms |

Some chips also need a temperature measurement for every pressure reading, which can double the wait.

`read()` returns a finished measurement and may wait for it. The other option was two functions, one to start and one to fetch the result. That makes the wait visible, but then every application has to handle "not ready yet", even with sensors that always have a reading.

**The best argument against waiting** is that the same call can take 0.5 ms with one sensor and 512 ms with another. Swapping sensors could upset a control loop whose code never mentions time. That is why each driver must document its longest wait. Waiting also doesn't have to stop the rest of the program: `hal::sleep_for()` lets an RTOS run other tasks.

## No streaming

Most absolute sensors produce 200 samples per second or fewer, and the fastest barometers about 500. Asking for each one is practical at those rates.

Three of the digital absolute parts measure more than 1,000 times per second: the Honeywell HSC, the FXPS7115 and the absolute versions of the MS4525DO. None of them lists a buffer for its samples, so a streaming interface would have nothing extra to collect from them. The chips that do have buffers are mostly slower ones, which use them to save power.

**What single reads can't do** is promise evenly spaced samples, or show that one was missed. Calculating vertical speed needs both. If a driver or application needs that, the answer is again a new interface, which delivers blocks of samples together with their rate.

## What else was left out

- **Altitude** is a calculation from pressure and the pressure at sea level, which changes with the weather. It belongs in a helper function, not in every driver.
- **Temperature** already has an interface. A chip that measures both offers a `hal::temperature_sensor` as well.
- **Averaging and filter settings** differ on every chip, so they stay in each driver.

## If you're writing a driver

- Document the longest wait for the settings you use. Take it from the datasheet's maximum, not the typical value, and include any temperature measurement.
- Wait with `hal::sleep_for()`, and don't hold the bus while waiting. If the sensor can fail to finish, give up after a time limit and throw `hal::timed_out`.
- If the sensor measures continuously and you return its latest sample, document how old that sample can be.
- Convert to micropascals once, at the end, and round to the nearest.
- Check the conversion for overflow *before* its division. A 24-bit count times a 10 bar range in micropascals is 1.7 × 10¹⁹, which doesn't fit in 64 bits. The same count with a 1 bar range does.
- Expect small negative values near a vacuum. They come from the sensor's offset error.

## How far to trust the numbers

The survey is good enough to choose a unit, but don't design a product from it:

- An automated reader took the values from datasheet text. Nobody has checked them by eye against the original pages.
- Some datasheets were copies hosted by distributors or other third parties.
- Gaps are marked "not found" or "unclear", and there are many. They don't affect the decisions above.
- One product we left out goes higher. Bare manganin foils for shock-wave research are rated past 400 kilobars (4 × 10¹⁰ Pa), but they are raw material for a sensor, not a finished one. Micropascals would cover them; nanopascals wouldn't. ([source]())

<!-- cspell:ignore micropascal micropascals nanopascals Pirani FXPS datasheet kilobars -->
<!-- Part and company names below aren't in the dictionary -->
<!-- cspell:disable -->

## Appendix: the sensors we looked at

36 absolute sensors and 7 gauge or differential ones, in the order chips, water, automotive, industrial, vacuum, then gauge and differential.

Three columns are easy to mix up:

- **Smallest step** is how much one count is worth. It says nothing about how good the reading is.
- **Noise** is how much repeated readings jump around (RMS, at the quietest setting).
- **Accuracy** is how far the reading can be from the true pressure.

Also:

- **Corrected by** says who applies the temperature correction: the sensor itself, or the driver on the microcontroller ("host").
- **Buffer** is how many samples the sensor can store.
- For analog sensors, the step column gives the sensitivity, and the time column gives the response time.
- Values marked *calc.* were calculated, not quoted.
- An asterisk (\*) after a name means there is a [note about its datasheet](#datasheet-notes).

### Barometer chips

| Sensor | Output | Range (Pa) | Smallest step | Noise | Accuracy | One measurement (shortest / longest) | Highest rate | Buffer | Corrected by | Source |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| **BMP180**, Bosch | I2C | 30,000 to 110,000 | 1 Pa | 3 Pa; 2 Pa with software averaging | -400 / +200 Pa max, -100 typ, 0 to 65 °C | 3 ms typ, 4.5 max (ultra low power) / 17 typ, 25.5 max (ultra high res.); 51 / 76.5 software mode. Pressure only | 128 Hz | none listed | host | [Rev 2.3, tables 1, 3, 4, p. 6-13]() |
| **BMP280**, Bosch | I2C, SPI | 30,000 to 110,000 | 1/256 Pa (Bosch 64-bit formula, Q24.8). ADC step 0.16 Pa at x16 | 1.3 Pa; 0.2 Pa with IIR filter | ±100 Pa, 0 to 65 °C | 5.5 typ, 6.4 max / 37.5 typ, 43.2 max ms, incl. temperature | 182 Hz typ, 157 min | none listed | host | [Rev 1.26, tables 2, 4, 8, 13, p. 8-23]() |
| **BMP390**, Bosch | I2C, SPI | 30,000 to 125,000 | No fixed step: Bosch code returns floating point. ADC step 0.085 Pa at x32 | 0.9 Pa, IIR off | ±50 Pa, 0 to 65 °C | 4.82 typ, 5.70 max / 69.46 typ, 78.09 max ms, incl. temperature | 200 Hz | 512 bytes | host | [Rev 1.7, tables 2, 6, 8, 23, p. 7-28]() |
| **BMP581**\*, Bosch | I2C, I3C, SPI | 30,000 to 125,000 | 1/64 Pa | 0.08 Pa (x128) | ±30 Pa, -5 to 65 °C; ±75 Pa, -40 to 85 °C after soldering | Pressure 1.0 / 80.4 ms typ, ±5%; temperature adds 1.0 / 20.8 ms. *Calc. max: (80.4 + 20.8) x 1.05 = 106.3 ms* | 489 Hz (table 4), 498 Hz (table 9) | 32 pressure samples | sensor | [Rev 1.13, tables 1, 4, 7, 9, p. 8-22]() |
| **BMP585**\*, Bosch | I2C, I3C, SPI | 30,000 to 125,000 | 1/64 Pa | 0.08 Pa (x128) | ±60 Pa after soldering (extended range) | Pressure 1.0 / 80.4 ms typ, ±5% | 480, 489 and 498 Hz all appear | 32 pressure samples | sensor | [Rev 1.0, tables 1, 4, 9, p. 8-24]() |
| **LPS22HB**, ST | I2C, SPI | 26,000 to 126,000 | 25/1024 Pa (4096 LSB/hPa) | 0.75 Pa (filter on) | ±100 Pa, 0 to 65 °C; ±10 Pa after one-point calibration | not found | 75 Hz | 32 | sensor | [DocID027083 Rev 6, tables 2, 3, 17]() |
| **LPS22DF**, ST | I2C, I3C, SPI | 26,000 to 126,000 | 25/1024 Pa (4096 LSB/hPa) | 0.34 Pa | ±20 Pa, -20 to 65 °C, 66 to 126 kPa; ±45 Pa full range | 1.2 / 33.4 ms, typ. Max not found | 200 Hz | 128 | sensor | [DS13316 Rev 3, tables 2, 17, 20](); [AN5699 Rev 2, table 3]() |
| **DPS310**, Infineon | I2C, SPI | 30,000 to 120,000 | No fixed step: host scales a 24-bit result. Datasheet: "Pressure data resolution 0.06 PaRMS" (its unit suggests noise, not a step) | 0.5 Pa (64x) | ±100 Pa | 3.6 / 206.8 ms, pressure only. *Calc. with temperature at 128x: 2 x 206.8 = 413.6 ms* | 128 Hz | 32 | host | [Rev 1.0, tables 7, 9, 16, p. 9-30]() |
| **DPS368**, Infineon | I2C, SPI | 30,000 to 120,000 | No fixed step, as DPS310. "Resolution 0.06 PaRMS" | 0.2 Pa | ±100 Pa | 3.6 / 206.8 ms, pressure only | 128 Hz | 32 | host | [Rev 1.0 preliminary, tables 3, 7, 16, p. 7-31]() |
| **MPL3115A2**, NXP, now ST | I2C | 20,000 to 110,000; calibrated from 50,000 | 1/4 Pa | 1.5 Pa (128x) | ±400 Pa, 50 to 110 kPa | 6 / 512 ms. Datasheet calls this "minimum time between data samples" | 100 Hz (one-shot); 1 Hz automatic | 32 | sensor | [Rev 8.1, tables 5, 46, p. 7-33]() |
| **MS5611-01BA03**\*, TE | I2C, SPI | 1,000 to 120,000; full accuracy from 45,000 | 1 Pa (datasheet formula, 0.01 mbar) | 1.2 Pa (OSR 4096) | ±150 Pa at 25 °C; ±350 Pa, -20 to 85 °C | 0.54 typ, 0.60 max / 8.22 typ, 9.04 max ms per conversion; a reading needs two. *Calc. max: 2 x 9.04 = 18.08 ms* | No continuous mode. *Calc. at OSR 256: 1 / (2 x 0.60 ms) = 833 Hz, before bus time* | none listed | host | [DA5611-01BA03_011, 2012, p. 1-8]() |
| **ICP-10111**, TDK | I2C | 30,000 to 110,000 (max 25,000 to 115,000) | "Resolution 0.01 Pa"; appears to be the output step. Host scales it | 0.4 Pa | ±100 Pa, 95 to 105 kPa; ±150 Pa full range | 1.6 typ, 1.8 max / 83.2 typ, 94.5 max ms | not found | none listed | host | [DS-000186 Rev 1.2, tables 1-3, p. 6-19]() |

### Water depth and waterproof

| Sensor | Output | Range (Pa) | Smallest step | Noise | Accuracy | One measurement (shortest / longest) | Highest rate | Buffer | Corrected by | Source |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| **MS5837-30BA**\*, TE | I2C | 0 to 3,000,000 | Unclear. First-order text says 0.25 mbar = 25 Pa; the second-order formula divides by 10 to give mbar, so one count is 0.1 mbar = 10 Pa | 20 Pa (OSR 8192) | ±10,000 Pa (0 to 20 bar) and ±20,000 Pa (0 to 30 bar), 0 to 45 °C | 0.54 typ, 0.60 max / 16.44 typ, 18.08 max ms per conversion; needs two. *Calc. max: 2 x 18.08 = 36.16 ms* | No continuous mode. *Calc. 833 Hz, as MS5611* | none listed | host | [Rev C2, p. 2-12]() |
| **MS5803-14BA**, TE | I2C, SPI | 0 to 1,400,000 | 10 Pa (0.1 mbar) | 20 Pa (OSR 4096) | ±2,000 Pa (0 to 6 bar), 0 to 40 °C; -15,000 / +2,000 Pa at 14 bar | 0.54 typ, 0.60 max / 8.22 typ, 9.04 max ms per conversion; needs two | No continuous mode. *Calc. 833 Hz* | none listed | host | [DA5803-14BA_006, p. 1-12]() |
| **LPS28DFW**\*, ST | I2C, I3C | 26,000 to 126,000 or 406,000 | 25/1024 Pa or 25/512 Pa | 0.32 Pa; 0.57 Pa in the 406 kPa mode | ±50 Pa, 0 to 65 °C, 86 to 116 kPa; ±0.36% of reading above 126 kPa | not found for this part; its near-identical ILPS28QSW is 1.2 / 33.4 ms | 200 Hz | 128 | sensor | [DS13317 Rev 1, tables 1, 2, 19, 22]() |
| **ILPS28QSW**\*, ST | I2C, I3C | 26,000 to 126,000 or 406,000 | 25/1024 Pa or 25/512 Pa | 0.32 Pa; 0.57 Pa in the 406 kPa mode | ±100 Pa, 0 to 65 °C, 66 to 126 kPa | 1.2 / 33.4 ms, typ. Max not found | 200 Hz | 128 | sensor | [DS13905 Rev 1, tables 2, 21, 25](); [AN5778 Rev 2, table 3]() |
| **LPS27DEWO**\*, ST | I2C, I3C, SPI | 26,000 to 126,000 or 606,000 | 1/27 Pa or 2/27 Pa (2700 or 1350 LSB/hPa) | 0.32 Pa; 0.60 Pa in the 606 kPa mode | ±30 Pa, 0 to 65 °C, 86 to 116 kPa | 1.2 / 33.4 ms, typ. Max not found | 200 Hz | 128 | sensor; nonlinearity correction is off by default and must be added in software (§4.6) | [DS14762 Rev 1, tables 2, 20, 23](); [AN6516 Rev 1]() |

### Automotive

| Sensor | Output | Range (Pa) | Smallest step | Noise | Accuracy | One measurement (shortest / longest) | Highest rate | Buffer | Corrected by | Source |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| **MPXA6115A**, NXP, now ST | analog, ratiometric | 15,000 to 115,000 | Sensitivity 45.0 mV/kPa = 4.5e-5 V/Pa | not found | ±1.5% of span, 0 to 85 °C | Response 1.0 ms typ (10-90%) | analog | none | sensor | [Rev 7.3, table 3](); [DS15255 (MPXHZ)]() |
| **KP236**, Infineon | analog, ratiometric | 40,000 to 115,000 | Sensitivity 53.3 mV/kPa = 5.33e-5 V/Pa | 1.8 mV below 1 kHz. *Calc. 1.8 / 53.3 = 34 Pa* | ±1,000 Pa, 0 to 85 °C | Response 0.65 ms typ, 1.0 max | analog | none | sensor | [Rev 1.0, tables 7-9, p. 19-21]() |
| **KP229E2701** (turbo manifold), Infineon | analog, ratiometric | 10,000 to 300,000 | Sensitivity 14.7 mV/kPa = 1.47e-5 V/Pa | 1.8 mV below 1 kHz. *Calc. 1.8 / 14.7 = 122 Pa* | ±2,500 Pa, 0 to 100 °C | Response 0.65 ms typ, 1.0 max | analog | none | sensor | [Rev 1.0, tables 7-9, p. 19-21]() |
| **FXPS7115DI4S**, NXP, now ST | I2C, SPI | 40,000 to 115,000 | 6250/4667 Pa (about 1.34 Pa; 746.72 LSB/kPa, 16-bit data request). 10.7 or 21.4 Pa in other formats | 2 LSB max, 12-bit. *Calc. 2 / 46.67 = 43 Pa* | ±1,250 Pa typ, 0 to 85 °C | Always running. Response 0.42 ms max (1 kHz filter), 0.53 ms max (800 Hz) | Output rate not stated. Signal-chain sample time 48 µs typ (*calc. 20.8 kHz*), filtered to 1 kHz | none listed | sensor | [DS15171 Rev 1, tables 7, 65, 104, 105]() |
| **NTM88Jxx5S** (tire; its datasheet doesn't say what it measures from), NXP, now ST | on-chip microcontroller and radio | 90,000 to 1,110,000 | 1,000 Pa | not found | Per-code limits; drift ±8,000 Pa | 2,048 µs settling per raw sample listed; total not found | not found | none | sensor | [DS15132 Rev 1, tables 7, 15, p. 10-15]() |

### Industrial

| Sensor | Output | Range (Pa) | Smallest step | Noise | Accuracy | One measurement (shortest / longest) | Highest rate | Buffer | Corrected by | Source |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| **HSC series**, Honeywell | analog, I2C or SPI | Absolute: 0 to 100,000 up to 0 to 1,000,000 | *Calc. for 1 bar, 10-90% output: 100,000 / (0.8 x 2^14) = 15625/2048 Pa, about 7.63 Pa.* "Output resolution" of 12 bits min appears to mean usable resolution: *calc. 24.4 Pa* | not found | ±0.25% of span; total error ±1% | 0.46 ms typ | about 2,000 Hz | none listed | sensor | [50099148 issue A, tables 5-10, p. 9-16]() |
| **ABP2 series**, Honeywell | analog, I2C or SPI | Absolute: 0 to 100,000 up to 0 to 2,000,000 | *Calc. for 1 bar: 100,000 / (0.8 x 2^24) = 0.00745 Pa; for 20 bar 0.149 Pa.* "Resolution" of 14 bits appears to mean usable resolution: *calc. 6.1 Pa at 1 bar* | not found | ±0.25% of span; total error ±1.5% | 5 ms (host told to wait at least 5 ms) | 204 Hz typ, 161 min | none | sensor | [32350268 issue I, tables 2, 6, 14, 23]() |
| **MPR series**, Honeywell | I2C, SPI | Absolute: 0 to 100,000 up to 0 to 250,000 | *Calc. for 1 bar: 0.00745 Pa.* "Resolution" of 13.0 bits min appears to mean usable resolution: *calc. 12.2 Pa* | not found | ±0.25% of span; total error ±1.5% after auto-zero | about 5 ms | 200 Hz typ | none | sensor | [32332628 issue A, tables 5-9, p. 4-18]() |
| **PTB330** barometer, Vaisala | RS-232/485/422, analog | 5,000 to 110,000 or 50,000 to 110,000 | "Resolution 0.01 hPa" = 1 Pa (class A); meaning unclear | Not found. Repeatability ±3 Pa | ±15 Pa, -40 to 60 °C (class A) | Response 2 s (class A), 1 s (class B); 4 s at power-up | 5 or 10 Hz by class (column split unclear) | not found | not found | [B210708EN-E, 2013](); [specifications]() |
| **Digiquartz 1000/6000/9000**, Paroscientific | RS-232, RS-485 | 20 ranges: 48,000 to 110,000 up to 0 to 276,000,000 | Text output, up to 13 decimals. "Resolution" 0.5 ppb at best, filter setting 13; appears to mean noise-limited resolution. *Calc. for 16 psia: 0.5e-9 x 110,316 = 55 µPa* | Not given separately | 0.01% typ | 1 ms (678 ppm resolution) / 290 s; default 666 ms | About 418 Hz at 1 ms, 57,600 baud; TH command up to 180 Hz | not found | sensor | [Datasheet 01.2019](); [manual 8819-001 AE, §5.4, tables 6-1, 7-1]() |
| **PAA-33X**, Keller | RS-485, analog | 0 to 100,000 up to 0 to 100,000,000 (also 80,000 to 120,000) | "Resolution 0.002% FS"; meaning unclear. *Calc. 2 Pa at 1 bar, 2,000 Pa at 1,000 bar* | not found | ±0.05% of full scale, 10 to 40 °C | Not found. *Calc. 1 / 400 Hz = 2.5 ms* | 400 Hz | not found | sensor | [Edition 06/2020]() |
| **P3 Top Class BlueLine / P3MBP BlueLine**\*, HBK (HBM) | strain-gauge bridge, 1 mV/V | 0 to 500, 1,000 or **1,500 MPa** (1.5e9 Pa, 15,000 bar) | Sensitivity 1 mV/V at full scale. *Calc. at 15,000 bar: 6.7e-13 V/V per Pa* | not found | Class 0.25 / 0.4 / 0.6 (Top Class) for the three ranges | Not found. Natural frequency 100 kHz | analog | none | not found | [B02249_05 (French)](); [product page]() |

### Vacuum

| Sensor | Output | Range (Pa) | Smallest step | Noise | Accuracy | One measurement (shortest / longest) | Highest rate | Buffer | Corrected by | Source |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| **627F Baratron** (capacitance), MKS | 0 to 10 V | Full scale 2.67 to 3,330,000 (0.02 to 25,000 Torr) | Sensitivity 10 V / full scale. Resolution 0.002% of full scale: *calc. at 0.02 Torr: 2e-5 x 2.67 = 53 µPa* | not found | 0.12% of reading; 0.15% on low ranges | not found | analog | none | not found | [627F_8/21]() |
| **690A / AA06A Baratron** (capacitance), MKS | Through a controller: 0 to 10 V, RS-232 | Full scale 13.3 to 3,330,000 (0.1 to 25,000 Torr). Usable down to 2-3e-5 of full scale: *calc. 267 µPa* | Resolution 1e-6 of full scale: *calc. at 0.1 Torr: 1e-6 x 13.3 = 13.3 µPa* | not found | 0.12% of reading; 0.05% optional | 1, 40 or 400 ms, set on the controller | analog | none | heated to 45 °C (690A) | [690A guide, 1/18](); [AA06A_08/26]() |
| **CDG025D** (capacitance), INFICON | 0 to 10 V | Full scale 13.3 to 133,000. Lowest reading 0.01% of full scale: *calc. 1.33 mPa* | Resolution 0.003% of full scale: *calc. 0.40 mPa* | not found | 0.2 to 0.5% of reading by range | Response 30 or 130 ms by range | analog | none | not found | [tiba33e1-h]() |
| **925 MicroPirani** (thermal), MKS | RS-232/485, EtherCAT, analog | 0.00133 to atmosphere (1e-5 Torr) | "16 bit" output; step in Pa not found | not found | ±5% of reading, 1e-3 to 100 Torr; ±25% above 100 Torr; nitrogen | not found | not found | none | not found | [925_01/20]() |
| **MPT 200** (Pirani + cold cathode), Pfeiffer | RS-485 | 5e-7 to 100,000 | 4-digit mantissa and exponent. *Calc. at 5e-7 Pa: 1e-10 Pa = 0.0001 µPa* | not found | ±25% of reading (low), ±10% (middle), ±30% (above 10 hPa); nitrogen | "Measuring cycle" 10 ms | *Calc. 100 Hz* | none | not found | [PG0025BEN ed. D]() |
| **BPG402** (Pirani + hot cathode), INFICON | 0 to 10 V logarithmic, RS-232, fieldbus | 5e-8 to 100,000 | Logarithmic, 4,000 codes per decade: *calc. 0.058% of reading, 2.9e-11 Pa at the bottom* | not found | ±15% of reading, 1e-6 to 1 Pa | Not found; settles under 4 s after a filament change | one message about every 6 ms: *calc. 167 Hz* | none | not found | [tiba31e1-g](); [manual]() |
| **IE414 / IE514** (hot cathode), INFICON | Bare sensor; needs a controller (IM540) | IE414: 2e-9 to 1. IE514: **2e-10** to 0.01 | Not applicable. Sensitivity 17 / 6.25 per mbar | not found | not found | not found | IM540 display rate 4 Hz | none | not found | [tiba70e1-b](); [IM540]() |

### Gauge and differential

| Sensor | Kind | Output | Range (Pa) | Smallest step | Noise | Accuracy | One measurement (shortest / longest) | Highest rate | Buffer | Corrected by | Source |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| **SDP31 / SDP32**, Sensirion | diff | I2C | -500 to 500 / -125 to 125 | 1/60 Pa / 1/240 Pa | not found | 0.1 / 0.08 Pa at zero, plus 3% of reading | 45 ms typ, 50 max (triggered) | 2,000 Hz typ | none listed | sensor | [Version 1, 12/2017, p. 2-10]() |
| **SDP36 / SDP37**, Sensirion | diff | analog, ratiometric | -50 to 500 / -12.5 to 125 (linear) | Sensitivity not stated as V/Pa; formulas in §3.2 | 0.5 mV | 0.1 / 0.08 Pa at zero, plus 3% of reading | Response under 5 ms (fast), under 9 ms (slow) | analog | none | sensor | [v1.2, 06/2024, p. 2-5]() |
| **SDP8xx digital**, Sensirion | diff | I2C | -500 to 500 / -125 to 125 | 1/60 Pa / 1/240 Pa | not found | 0.1 / 0.08 Pa at zero, plus 3% of reading | 45 ms typ, 50 max (triggered) | 2,000 Hz typ | none listed | sensor | [Version 1.1, 04/2019, p. 2-10]() |
| **SDP600-25Pa**, Sensirion | diff | I2C | -25 to 25 | **1/1200 Pa** (scale factor at 16 bits) | not found | 0.1 to 0.2 Pa at zero, plus 3% of reading | 1.3 ms (10-bit) / 4.6 ms typ (12-bit); 16-bit time not found | not found | not found | sensor | [Version 1.7, 09/2012]() |
| **MPX5010 / MPXV5010**, NXP, now ST | diff, gauge | analog | 0 to 10,000 | Sensitivity 450 mV/kPa = 4.5e-4 V/Pa | not found | ±5% of span, 0 to 85 °C | Response 1.0 ms typ | analog | none | sensor | [DS15238 Rev 1, table 6]() |
| **MS4525DO**, TE | gauge, diff, abs versions (all ranges) | I2C, SPI | 6,895 to 1,034,000 full scale (1 to 150 psi) | *Calc. for 0 to 1 psi: 6,894.76 / (0.8 x 16383) = 0.526 Pa* | not found | ±0.25% of span; total error ±1% | 0.5 ms | *Calc. 1 / 0.5 ms = 2,000 Hz* | none listed | sensor | [10/2013 and 02/2015 pages]() |
| **SP210**, Superior Sensor | diff | I2C, SPI | ±250 up to ±2,500 | *Calc. on the ±250 Pa range: 250 / (0.9 x 2^15) = 0.0085 Pa* | Not found | 0.05% typ, 0.1% max of range | 60 ms to first settled sample | 498 Hz typ | none listed | sensor | [DS-0002 Rev E]() |

### Datasheet notes

None of these changes a decision above. Every value fits easily in micropascals.

| Sensor | Note |
| --- | --- |
| BMP581, BMP585 | Apparent typos: the datasheets give more than one maximum continuous rate (489 and 498 Hz for the BMP581; 480, 489 and 498 Hz for the BMP585) |
| MS5837-30BA | Apparent typo: the datasheet says 0.25 mbar output resolution in one place, while its second-order formula implies 0.1 mbar |
| LPS28DFW, ILPS28QSW | Apparent typo: the text gives 2096 LSB/hPa for the 406 kPa mode, but the specification table gives 2048. The table uses 2048 |
| LPS27DEWO | Unusual but consistent: the datasheet and application note both give 2700 and 1350 LSB/hPa |
| MS5611 | Values are from the 2012 datasheet. TE's current revision was not available |
| HBK P3 BlueLine | Decides the highest pressure. The range and "absolute" come from the French datasheet and match the English product page |

<!-- cspell:enable -->
