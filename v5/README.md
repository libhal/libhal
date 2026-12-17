# libhal v5

libhal v5 addresses major design concerns from v4. Interfaces stay synchronous, while concurrency becomes a property of the runtime: drivers block through a pluggable waiter seam that a platform, RTOS, or fiber runtime implements.

## Changes from v4

### Foundational

- **Modules First**: Migrate from headers to C++20 modules for all code and libraries
- **Waiter Seam**: All libhal interfaces are synchronous. Peripheral drivers that wait on interrupts or DMA block through a `hal::notifier`, which wakes the calling context's `hal::blocking_waiter`. Platforms install a default waiter provider (e.g. WFI on Cortex-M, std-based on hosts) and runtimes such as an RTOS or fibers replace it, so blocking calls idle the CPU or yield to other contexts without the interfaces changing. Composite drivers only call `hal::sleep_for` and the blocking APIs of the interfaces they hold.
- **Callbacks for Events**: Interfaces expose non-blocking access to state and data plus a callback for "state changed" (e.g. `hal::edge_triggered_interrupt`, `hal::serial_interrupt`, `hal::can_interrupt`). Blocking waits and polling loops are built on top of those callbacks outside of the interfaces. Each interface accepts one callback at a time. Registering a callback returns a `hal::subscription`, and destroying the subscription removes the callback.
- **Compile-Time Lifetime Safety**: Drivers hold non-owning references (`hal::ref`, `hal::static_ref`) to objects owned by a `hal::owner`, all annotated for Clang 23's lifetime safety analysis (`-Wlifetime-safety`), which catches dangling driver references at compile time.
- **No Timeout Parameters**: Transfer operations are bounded by the hardware; their fault timeouts are a property of each implementation, set at construction, rather than a parameter of the interface.
- **Labelled ABI**: Namespace becomes `hal::inline v5` to label ABIs and support future backwards compatibility
- **Strongly Typed Units**: Migrate to mp-units library. Single precision float for most units, unsigned 32-bit integer for frequency
- **Factor Out Dependencies**: Extract generic libraries into standalone components:
  - inplace_function (or alternative)
  - scatter_span
- **Tagged Callbacks**: All interface callbacks include unique first parameter tag type (e.g., `struct my_tag{};`) for exception disambiguation
- **Scatter Span Usage**: All span-accepting APIs must accept scatter_span

### Policies

- Use `std::pmr::polymorphic_allocator` for dynamic memory allocation during program initialization or `dyninit` time
- Peripherals that must be torn down and reused live in a `static constinit hal::reusable<T>` and are created with `emplace(storage, ...)`, which returns a `hal::owner<T>`; destroying the owner resets the peripheral
- Objects whose concrete type should stay private are allocated with `hal::make_owner` and handed out as `hal::owner<interface>`; the caller chooses where the memory comes from through the allocator
- Resources that a manager returns by value from `acquire_*()` go on the heap with `hal::make_owner_from<interface>(allocator, [&] { return manager.acquire_x(...); })`, which constructs the result in place, so the resource doesn't need to be movable. Name the interface as the template argument instead of converting the returned owner, so Clang can still check what the resource borrows
- Managers and resource drivers are constructed in a similar way to v4 except
  with more flexibility:
  - Adapters can be returned by value
  - Resources whose type should stay private are returned as
    `hal::owner<interface>`.
  - Fixed sets of resources that are owned by their manager are handed out as
    `hal::ref`.

### Interfaces

- Replace `hal::io_waiter` with the `hal::waiter`/`hal::notifier` seam
- `hal::zero_copy_serial` becomes default serial implementation

### Open Questions

1. Where should container libraries like `circular_buffer` and
   `allocated_buffer` go?

## Changes to v4 After Split

- Move v5 motor & servo interfaces into v4
- Move USB interfaces to v4
- Potential ABI break: Change v4 symbols to `hal::inline v4`
- Deprecate the following interfaces:
  - `hal::can`: too much responsibility
  - `hal::pwm`: too much responsibility
  - `hal::interrupt_pin`: Replaced by `hal::edge_triggered_interrupt`
  - (more to be determined)
- Move the following v5 interfaces into v4:
  - `hal::spi_channel`
  - `adc16`, `adc24`, `stream_adc16`
  - `dac16`, `stream_dac16`
  - `pwm_group_frequency`
  - `pwm_duty_cycle16`
  - Extended CAN interfaces (not `hal::can`)
  - USB interfaces
-
