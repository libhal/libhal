# lifetime

Drivers often retain references to a bus, a lock, or another resource. Those
resources must remain alive for as long as the driver uses them. libhal provides
common ownership and borrowing conventions so independently written drivers can
express these relationships through their public interfaces.

`hal::owner<T>` gives one object responsibility for ending a resource's lifetime.
It destroys the complete implementation even when held through a base interface
that has no virtual destructor. Storage can come from `hal::reusable<T>` in
static storage or from an explicitly supplied allocator through `hal::make_owner`.
This lets applications choose their storage policy while returning the same
owner type to callers.

`hal::ref<T>` represents a borrowed dependency, and its lifetime annotations help
Clang diagnose references that outlive their owners. `hal::static_ref<T>` instead
checks at construction that an object has static storage duration, allowing a
driver to retain it without tying its own lifetime to a local owner.
`hal::static_span<T>` makes the same check for an array, such as a receive
buffer that a driver keeps for the rest of the program. For static objects that should never be destroyed, `hal::no_destroy<T>` also avoids
registering an exit-time destructor on bare-metal targets.

```{doxygenstruct} hal::no_bare_new_mixin
```

```{doxygenclass} hal::no_destroy
```

```{doxygenclass} hal::owner
```

```{doxygenclass} hal::ref
```

```{doxygenclass} hal::reusable
```

```{doxygenstruct} hal::reusable_busy
```

```{doxygenclass} hal::static_ref
```

```{doxygenclass} hal::static_span
```

```{doxygenconcept} hal::factory_of
```

```{doxygenconcept} hal::pointer_convertible_to
```

```{doxygentypedef} hal::factory_owner_t
```

```{doxygenfunction} hal::no_destroy
```

```{doxygenfunction} hal::make_owner
```

```{doxygenfunction} hal::make_owner_from
```
