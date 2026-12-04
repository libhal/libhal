# subscription

An interrupt source can retain a callback long after the registration call
returns. The registration therefore needs a lifetime of its own: it must end
before either the callback or the source is destroyed. `hal::subscription`
represents that registration and unregisters the callback when destroyed or
reset. Storing the returned handle keeps the callback registered; discarding it
unregisters immediately.

The handle stores a pointer to the source and a function that unregisters from
that source. Moving it transfers responsibility for unregistering and leaves
the old handle empty. The cleanup function must be `noexcept` because it runs
from the destructor. This gives different callback interfaces the same small,
move-only handle without allocating a separate registration object.

The callback APIs using this handle allow one subscriber per source and reject a
second registration with `hal::subscription_busy`. Reset the existing handle
before subscribing again. Registration and cleanup happen outside interrupt
context; the source implementation must make removal safe with respect to its
interrupt handler.

In a composite object, declare subscription members after the callbacks and
state they use, so subscriptions are destroyed first. Register only after that
state is ready. The source must outlive the handle, and the callback must remain
alive until the registration ends. These lifetime and source contracts are what
make automatic cleanup work.

```{doxygenclass} hal::subscription
```

```{doxygenstruct} hal::subscription_busy
```
