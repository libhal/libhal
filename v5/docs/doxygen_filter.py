# Copyright 2026 Khalil Estell and the libhal contributors
#
# Licensed under the Apache License, Version 2.0 (the "License");
# you may not use this file except in compliance with the License.
# You may obtain a copy of the License at
#
#      http://www.apache.org/licenses/LICENSE-2.0
#
# Unless required by applicable law or agreed to in writing, software
# distributed under the License is distributed on an "AS IS" BASIS,
# WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
# See the License for the specific language governing permissions and
# limitations under the License.

"""Render inline version namespaces with the public spelling used by callers."""

from pathlib import Path
import re
import sys

# Doxygen otherwise drops the outer namespace in C++23's nested inline syntax.
# hal::inline v5 becomes hal, and hal::usb::inline v5 becomes hal::usb.
source = Path(sys.argv[1]).read_text()
source = re.sub(r"\bnamespace\s+(hal(?:::\w+)*)::inline\s+v[0-9]+",
                r"namespace \1", source)


def omit(match):
    # Retain source line numbers for Doxygen locations.
    return "\n" * match.group().count("\n")


# Sphinx does not parse C++23 explicit-object parameters yet. Render the
# arguments callers supply; the object itself is implicit at each call site.
source = re.sub(
    r"\bthis\s+pwm16_channel_view\s+p_self\s*"
    r"(?:\[\[clang::lifetimebound\]\])?\s*(?:,\s*)?", omit, source)
# Both constrained destructors describe the same public operation. Doxygen
# drops their constraints, which otherwise creates two identical signatures.
source = re.sub(
    r"~reusable\(\)\s*requires\s+std::is_trivially_destructible_v<T>"
    r"\s*=\s*default;", omit, source)
sys.stdout.write(source)
