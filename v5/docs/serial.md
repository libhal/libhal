# serial

```{doxygenclass} hal::serial
:members: configure, write, receive_buffer, receive_count
```

```{doxygenstruct} hal::serial::settings
:members: stop_bits, baud_rate, stop, operator<=>
```

```{doxygenenum} hal::serial::settings::parity
```

The `settings::parity` data member selects the parity mode for each frame.
Its default is `settings::parity::none`.

```{doxygenclass} hal::serial_interrupt
```

```{doxygenstruct} hal::serial_receive_callback
```

```{doxygenenum} hal::serial_event
```

```{doxygenfunction} hal::operator|
```

```{doxygenfunction} hal::operator&
```
