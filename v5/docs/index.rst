libhal v5 API documentation
===========================

This reference covers the v5 module APIs. Import ``hal`` to use them.
Inline version namespaces are shown with their public ``hal::`` spelling.

Hardware interfaces
-------------------

.. list-table::
   :widths: 30 70
   :header-rows: 0
   :stub-columns: 1

   * - Signals
     - :doc:`Analog <analog>`, :doc:`GPIO <gpio>`, :doc:`Interrupts <interrupts>`, :doc:`PWM <pwm>`
   * - Communication
     - :doc:`CAN <can>`, :doc:`I2C <i2c>`, :doc:`Serial <serial>`, :doc:`SPI <spi>`, :doc:`USB <usb>`
   * - Motion and sensing
     - :doc:`Motor <motor>`, :doc:`Sensors <sensors>`, :doc:`Servo <servo>`
   * - Timing and data movement
     - :doc:`Steady clock <steady_clock>`, :doc:`Memory copier <memory_copier>`

Resource management and coordination
------------------------------------

.. list-table::
   :widths: 30 70
   :header-rows: 0
   :stub-columns: 1

   * - Ownership and storage
     - :doc:`Lifetime <lifetime>`, :doc:`Memory <memory>`
   * - Coordination
     - :doc:`Locks <lock>`, :doc:`Subscriptions <subscription>`, :doc:`Waiter <waiter>`

Foundational types and utilities
--------------------------------

.. list-table::
   :widths: 30 70
   :header-rows: 0
   :stub-columns: 1

   * - Values and storage
     - :doc:`Units <units>`, :doc:`Containers <containers>`
   * - Library support
     - :doc:`Overview <hal>`, :doc:`Errors <error>`, :doc:`Functions and callbacks <functional>`

.. toctree::
   :hidden:
   :maxdepth: 1
   :caption: Hardware interfaces

   analog
   can
   gpio
   i2c
   interrupts
   memory_copier
   motor
   pwm
   sensors
   serial
   servo
   spi
   steady_clock
   usb

.. toctree::
   :hidden:
   :maxdepth: 1
   :caption: Resource management and coordination

   lifetime
   lock
   memory
   subscription
   waiter

.. toctree::
   :hidden:
   :maxdepth: 1
   :caption: Foundational types and utilities

   hal
   containers
   error
   functional
   units
