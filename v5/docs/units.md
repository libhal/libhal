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

libhal chooses the representation of each alias for embedded use. Most physical
quantities use `float`; `hal::hertz` uses a 32-bit unsigned integer because whole
hertz are sufficient for typical interface configuration and avoid floating
point operations for those values. Time intervals use
`std::chrono::nanoseconds` through `hal::time_duration`.

```{doxygentypedef} hal::time_duration
```

```{doxygentypedef} hal::common_rep_t
```

```{doxygentypedef} hal::hertz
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
