# spi

```{doxygenclass} hal::raw_spi_bus
```

```{doxygenclass} hal::spi_bus_manager
```

```{doxygenclass} hal::spi_bus_manager_base
```

```{doxygenclass} hal::spi_bus_channel
```

```{doxygenclass} hal::spi_channel
```

```{doxygenstruct} hal::spi_settings
```

```{doxygenenum} hal::spi_mode
```

```{doxygenfunction} hal::spi_bus_manager(raw_spi_bus &, basic_lock &) -> spi_bus_manager< raw_spi_bus >
```

```{doxygenfunction} hal::spi_bus_manager(Factory, basic_lock &) -> spi_bus_manager< std::invoke_result_t< Factory & > >
```
