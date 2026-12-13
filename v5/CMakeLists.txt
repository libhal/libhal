# Copyright 2024 - 2025 Khalil Estell and the libhal contributors
#
# Licensed under the Apache License, Version 2.0 (the "License");
# you may not use this file except in compliance with the License.
# You may obtain a copy of the License at
#
# http://www.apache.org/licenses/LICENSE-2.0
#
# Unless required by applicable law or agreed to in writing, software
# distributed under the License is distributed on an "AS IS" BASIS,
# WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
# See the License for the specific language governing permissions and
# limitations under the License.

cmake_minimum_required(VERSION 4.5)

project(libhal LANGUAGES CXX)
# libhal cmake utilities from libhal-cmake-util
# Source: https://github.com/libhal/libhal-cmake-util
find_package(LibhalCMakeUtil REQUIRED)

find_package(mp-units REQUIRED)
find_package(scatter_span REQUIRED)

libhal_project_init()
libhal_add_library(libhal
    MODULES
        modules/hal.cppm
        modules/analog.cppm
        modules/can.cppm
        modules/usb.cppm
        modules/units.cppm
        modules/gpio.cppm
        modules/sensors.cppm
        modules/motor.cppm
        modules/error.cppm
        modules/pwm.cppm
        modules/servo.cppm
        modules/steady_clock.cppm
        modules/interrupts.cppm
        modules/waiter.cppm
        modules/lock.cppm
        modules/i2c.cppm
        modules/spi.cppm
        modules/serial.cppm
        modules/memory.cppm
        modules/memory_copier.cppm
        modules/containers.cppm
        modules/functional.cppm
        modules/lifetime.cppm
        modules/subscription.cppm
)

target_link_libraries(libhal
    PRIVATE
        libhal::scatter_span
        mp-units::core
        mp-units::si
)

libhal_apply_compile_options(libhal)
libhal_install_library(libhal NAMESPACE libhal)
libhal_add_tests(libhal
    TEST_NAMES
        adc
        can
        interrupts
        i2c
        spi
        serial
        pwm
        servo
        motor
        units
        containers
        sensors
        pimpl
        waiter
        lock
        functional
        lifetime
        memory_copier
        subscription
        error
)

libhal_add_compile_checks(libhal
    FILES
        tests/compile_checks/lifetime_rejects.cpp
        tests/compile_checks/lifetime_analysis.cpp
        tests/compile_checks/subscription_rejects.cpp
        tests/compile_checks/subscription_analysis.cpp
        tests/compile_checks/spi_rejects.cpp
        tests/compile_checks/spi_analysis.cpp
        tests/compile_checks/pwm_analysis.cpp
        tests/compile_checks/units_rejects.cpp
)
