// Copyright 2026 Khalil Estell and the libhal contributors
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//      http://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.

#include <boost/ut.hpp>

import std;
import hal;

namespace {

static_assert(std::is_base_of_v<std::exception, hal::exception>);
static_assert(std::is_base_of_v<std::exception, hal::io_error>);
static_assert(std::is_base_of_v<hal::exception, hal::subscription_busy>);
static_assert(std::is_base_of_v<hal::exception, hal::reusable_busy>);
static_assert(
  std::is_base_of_v<hal::exception, hal::resource_unavailable_try_again>);
static_assert(std::is_base_of_v<hal::exception, hal::broken_pipe>);
static_assert(std::is_base_of_v<hal::exception, hal::no_buffer_space>);

// Every thread reserves RAM for its exceptions, so the base class only holds
// the vtable pointer, the instance and the error code. With 64-bit pointers,
// the error code is padded to 8 bytes.
static_assert(sizeof(hal::exception) == 3 * sizeof(void*));

void error_test()
{
  using namespace boost::ut;

  "hal exceptions can be caught as std::exception"_test = []() {
    // Setup
    int const driver = 0;
    std::string_view message;

    // Exercise
    try {
      throw hal::io_error(&driver);
    } catch (std::exception const& p_error) {
      message = p_error.what();
    }

    // Verify
    expect(message == "hal::io_error");
  };

  "hal::exception keeps its error code and instance"_test = []() {
    // Setup
    int const driver = 0;
    // Overwritten by the catch below, so its first value doesn't matter
    // NOLINTNEXTLINE(bugprone-invalid-enum-default-initialization)
    std::errc code{};
    void const* instance = nullptr;

    // Exercise
    try {
      throw hal::timed_out(&driver);
    } catch (hal::exception const& p_error) {
      code = p_error.error_code();
      instance = p_error.instance();
    }

    // Verify
    expect(std::errc::timed_out == code);
    expect(&driver == instance);
  };

  "hal::timed_out keeps its progress"_test = []() {
    // Setup
    int const driver = 0;
    hal::u32 progress = 0;

    // Exercise
    try {
      throw hal::timed_out(&driver, 7);
    } catch (hal::timed_out const& p_error) {
      progress = p_error.progress;
    }

    // Verify
    expect(that % 7 == progress);
  };

  "hal::timed_out reports no progress unless given it"_test = []() {
    // Setup
    int const driver = 0;

    // Exercise
    hal::timed_out const error(&driver);

    // Verify
    expect(that % 0 == error.progress);
  };

  "hal::resource_unavailable_try_again says to try again"_test = []() {
    // Setup
    int const driver = 0;

    // Exercise
    hal::resource_unavailable_try_again const error(&driver);

    // Verify
    expect(std::errc::resource_unavailable_try_again == error.error_code());
    expect(&driver == error.instance());
    expect(std::string_view(error.what()) ==
           "hal::resource_unavailable_try_again");
  };

  "hal::broken_pipe says how far the operation got"_test = []() {
    // Setup
    int const driver = 0;

    // Exercise
    hal::broken_pipe const error(&driver, 3);

    // Verify
    expect(std::errc::broken_pipe == error.error_code());
    expect(&driver == error.instance());
    expect(std::string_view(error.what()) == "hal::broken_pipe");
    expect(that % 3 == error.progress);
  };

  "hal::no_buffer_space says that data was lost"_test = []() {
    // Setup
    int const driver = 0;

    // Exercise
    hal::no_buffer_space const error(&driver);

    // Verify
    expect(std::errc::no_buffer_space == error.error_code());
    expect(&driver == error.instance());
    expect(std::string_view(error.what()) == "hal::no_buffer_space");
  };

  "busy exceptions are hal::exceptions with their own names"_test = []() {
    // Setup
    int const source = 0;
    hal::subscription_busy const subscription(&source);
    hal::reusable_busy const reusable(&source);

    // Exercise + Verify
    expect(std::errc::device_or_resource_busy == subscription.error_code());
    expect(std::errc::device_or_resource_busy == reusable.error_code());
    expect(&source == subscription.instance());
    expect(std::string_view(subscription.what()) == "hal::subscription_busy");
    expect(std::string_view(reusable.what()) == "hal::reusable_busy");
  };

  "what() names each exception"_test = []() {
    // Setup
    int const driver = 0;

    // Exercise + Verify
    expect(std::string_view(hal::no_such_device(0x42, &driver).what()) ==
           "hal::no_such_device");
    expect(std::string_view(hal::unknown(&driver).what()) == "hal::unknown");
    expect(std::string_view(hal::operation_not_supported(&driver).what()) ==
           "hal::operation_not_supported");
  };
}

}  // namespace

int main()
{
  error_test();
}
