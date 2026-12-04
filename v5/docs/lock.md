# lock

libhal includes the contracts that drivers need to work together, including
contracts for synchronization, ownership, callbacks, and physical quantities.
Keeping these supporting types alongside the hardware interfaces gives drivers
a common vocabulary without requiring a particular operating system or memory
allocation policy.

For example, a driver that exposes several resources on one device may need to
keep a sequence of bus transactions together. A lock prevents another execution
context from changing the device's state halfway through that sequence. The
application supplies the lock implementation, so the same driver can work with
an RTOS, a host operating system, or a bare-metal program.

`hal::basic_lock`, `hal::pollable_lock`, and `hal::timed_lock` provide the standard
C++ locking operations and can be used with compatible standard lock guards.
When every user of the resource runs in a single context, pass a
`hal::no_op_lock`; it satisfies the same interface and performs no locking.

```{doxygenclass} hal::basic_lock
```

```{doxygenclass} hal::no_op_lock
```

```{doxygenclass} hal::pollable_lock
```

```{doxygenclass} hal::timed_lock
```

```{doxygenconcept} hal::basic_lockable
```

```{doxygenconcept} hal::lockable
```

```{doxygenconcept} hal::timed_lockable
```
