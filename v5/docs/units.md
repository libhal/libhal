# units

Hardware interfaces exchange physical quantities: a PWM frequency, a measured
voltage, or a motor's angular velocity. A plain number leaves its unit implicit,
which makes it easy to pass the wrong quantity or miss a scale conversion.
libhal's physical quantity aliases use mp-units so units and dimensions are
part of the type. Compatible quantities can be converted according to the
library's conversion rules, while incompatible dimensions are rejected during
compilation.

Using mp-units gives drivers and applications an established, shared system for
quantities, unit conversions, and dimensional arithmetic. Drivers can describe
what a value means in their public interfaces instead of maintaining their own
unit conventions and conversion factors. Importing `hal` also exports the
mp-units core and SI modules used by these aliases.

## Basic types

These aliases provide the byte and integer types used throughout libhal, along
with the pin resistor configuration enum.

```{doxygentypedef} hal::byte
```

```{doxygentypedef} hal::u8
```

```{doxygentypedef} hal::u16
```

```{doxygentypedef} hal::u32
```

```{doxygentypedef} hal::u64
```

```{doxygentypedef} hal::usize
```

```{doxygentypedef} hal::uptr
```

```{doxygentypedef} hal::i8
```

```{doxygentypedef} hal::i16
```

```{doxygentypedef} hal::i32
```

```{doxygentypedef} hal::i64
```

```{doxygentypedef} hal::isize
```

```{doxygentypedef} hal::iptr
```

```{doxygenenum} hal::pin_resistor
```

## Physical quantities and time

Every interface exchanges whole numbers. They keep their full precision and need
no floating point hardware. Frequencies are whole hertz in a `hal::u32`. Time
intervals use `std::chrono::nanoseconds` through `hal::time_duration`.

Sensor readings, servo commands and motor velocities are whole numbers of a
small unit in a `hal::i64`. The micro units reach about ±9.2 × 10¹² of the full
unit, such as volts, and the nano units about ±9.2 × 10⁹. That leaves room to
add up readings for a long time, or to multiply two of them, without overflow.

Dividing a reading by a constant is fast. Dividing it by a value known only at
run time is slow on 32-bit microcontrollers.

```{doxygentypedef} hal::time_duration
```

```{doxygentypedef} hal::hertz
```

```{doxygentypedef} hal::microamperes
```

```{doxygentypedef} hal::microvolts
```

```{doxygentypedef} hal::micrometers
```

```{doxygentypedef} hal::microdegrees
```

```{doxygentypedef} hal::microdegrees_per_second
```

```{doxygentypedef} hal::micro_gravity
```

```{doxygentypedef} hal::nanoteslas
```

```{doxygentypedef} hal::micronewton_meters
```

```{doxygentypedef} hal::micropascals
```

```{doxygentypedef} hal::nanokelvin
```

```{doxygenvariable} hal::zero_celsius
```

```{cpp:struct} hal::standard_gravity
The unit of `hal::micro_gravity`: standard gravity, g, exactly 9.80665 m/s².
Accelerometer datasheets give their sensitivity in it.
```

## Converting readings

These functions convert a reading to a larger unit. By default the result is a
`hal::i64`, rounded to the nearest whole number. Ask for `float` to keep the
fraction:

```cpp
auto const reading = sensor.read();                  // 3,312,000 µV
auto const millivolts = hal::to_millivolts(reading); // 3312 mV
auto const volts = hal::to_volts<float>(reading);    // 3.312 V
```

```{doxygenfunction} hal::to_amperes
```

```{doxygenfunction} hal::to_milliamperes
```

```{doxygenfunction} hal::to_volts
```

```{doxygenfunction} hal::to_millivolts
```

```{doxygenfunction} hal::to_meters
```

```{doxygenfunction} hal::to_millimeters
```

```{doxygenfunction} hal::to_degrees
```

```{doxygenfunction} hal::to_degrees_per_second
```

```{doxygenfunction} hal::to_rpm
```

```{doxygenfunction} hal::to_gravity
```

```{doxygenfunction} hal::to_milli_gravity
```

```{doxygenfunction} hal::to_meters_per_second_squared
```

```{doxygenfunction} hal::to_microteslas
```

```{doxygenfunction} hal::to_newton_meters
```

```{doxygenfunction} hal::to_millinewton_meters
```

```{doxygenfunction} hal::to_pascals
```

```{doxygenfunction} hal::to_hectopascals
```

```{doxygenfunction} hal::to_kelvin
```

```{doxygenfunction} hal::to_millikelvin
```

```{doxygenfunction} hal::to_celsius
```

```{doxygenconcept} hal::sensor_conversion_rep
```

## Floating point quantities

These aliases hold a `float`. No interface takes or returns them. They are for
calculations in an application, and `hal::to_revolutions<float>()` returns one.

```{doxygentypedef} hal::common_rep_t
```

```{doxygentypedef} hal::acceleration
```

```{doxygentypedef} hal::velocity
```

```{doxygentypedef} hal::amperes
```

```{doxygentypedef} hal::volts
```

```{doxygentypedef} hal::kelvin
```

```{doxygentypedef} hal::revolutions
```

```{doxygentypedef} hal::angular_velocity
```

```{doxygentypedef} hal::rpm
```

```{doxygentypedef} hal::meters
```

```{doxygentypedef} hal::teslas
```

```{doxygentypedef} hal::newton_meter
```

## Percentages and scales

The percentage types and `hal::scale` provide libhal's own representation for
normalized controls such as duty cycle and motor power.

```{doxygenstruct} hal::scale
```

```{doxygenclass} hal::spercent
```

```{doxygenclass} hal::upercent
```

```{doxygentypedef} hal::upercent8
```

```{doxygentypedef} hal::upercent16
```

```{doxygentypedef} hal::upercent32
```

```{doxygentypedef} hal::spercent8
```

```{doxygentypedef} hal::spercent16
```

```{doxygentypedef} hal::spercent32
```

```{doxygenfunction} hal::scale(Value, Upper) -> scale< u16 >
```

```{doxygenfunction} hal::scale(Value, Lower, Upper) -> scale< u16 >
```
