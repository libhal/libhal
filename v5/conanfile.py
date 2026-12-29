#!/usr/bin/python
#
# Copyright 2024 - 2025 Khalil Estell and the libhal contributors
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

from conan import ConanFile
from conan.tools.cmake import CMake, cmake_layout, CMakeToolchain, CMakeDeps
from conan.tools.files import copy
from conan.errors import ConanInvalidConfiguration
from conan.tools.build import check_min_cppstd
from conan.tools.scm import Version
from pathlib import Path


required_conan_version = ">=2.2.0"


class libhal_conan(ConanFile):
    name = "libhal"
    license = "Apache-2.0"
    url = "https://github.com/libhal/libhal"
    homepage = "https://libhal.github.io/libhal"
    description = ("A collection of interfaces and abstractions for embedded "
                   "peripherals and devices using modern C++")
    topics = ("peripherals", "hardware", "abstraction", "devices", "hal")
    settings = "compiler", "build_type", "os", "arch"
    exports_sources = "modules/*", "tests/*", "CMakeLists.txt"
    package_type = "static-library"
    shared = False

    @property
    def _min_cppstd(self):
        return "23"

    @property
    def _compilers_minimum_version(self):
        # We may reduce these in the future.
        return {
            "gcc": ("14", "GCC 14+ required for libhal"),
            "clang": (
                "23",
                "Clang 23+ required for libhal (lifetime safety analysis)"
            ),
            "apple-clang": (
                "19.0.0",
                "Apple Clang 19+ for libhal"
            ),
            "msvc": (
                "193.4",
                "MSVC 14.34+ (Visual Studio 17.4+) for libhal"
            )
        }

    def _validate_compiler_version(self):
        """Validate compiler version against minimum requirements"""
        compiler = str(self.settings.compiler)
        version = str(self.settings.compiler.version)

        # Map Visual Studio to msvc for consistency
        compiler_key = "msvc" if compiler == "Visual Studio" else compiler

        min_versions = self._compilers_minimum_version
        if compiler_key not in min_versions:
            raise ConanInvalidConfiguration(
                f"Compiler {compiler} is not supported for C++20 modules")

        min_version, error_msg = min_versions[compiler_key]
        if Version(version) < min_version:
            raise ConanInvalidConfiguration(error_msg)

    def export_sources(self):
        # These files are in the root of the repository.
        root = Path(self.recipe_folder).parent
        copy(self, "LICENSE", src=root, dst=self.export_sources_folder)
        copy(self, "NOTICE", src=root, dst=self.export_sources_folder)

    def set_version(self):
        # Use latest if not specified via command line
        if not self.version:
            self.version = "latest"

    def validate(self):
        if self.settings.get_safe("compiler.cppstd"):
            check_min_cppstd(self, self._min_cppstd)

        self._validate_compiler_version()

    def build_requirements(self):
        self.tool_requires("cmake/[^4.5.0]")
        self.tool_requires("ninja/[^1.3.0]")
        self.test_requires("boost-ext-ut/2.3.1")
        self.tool_requires("libhal-cmake-util/[^5.0.16]")

    def requirements(self):
        # A 0.x caret only spans one minor (^0.2.0 is <0.3.0), so the range
        # goes up to 1.0.0 to pick up scatter_span's 0.x feature releases.
        # 0.2.0 is the first to iterate a scatter_span by element.
        self.requires("scatter_span/[>=0.2.0 <1]")
        self.requires("mp-units/[>=2.6.0+libhal.1 <2.7]@libhal",
                      options={
                          "freestanding": True,
                          "cxx_modules": True,
                          "std_format": False,
                          "import_std": False,
                          "contracts": "none",
                          "enable_rtti": False,
                      })

    def layout(self):
        build_path = Path("build") / (
            str(self.settings.arch) + "-" +
            str(self.settings.os) + "-" +
            str(self.settings.compiler) + "-" +
            str(self.settings.compiler.version)
        )
        cmake_layout(self, build_folder=str(build_path))

    def generate(self):
        tc = CMakeToolchain(self)
        tc.generator = "Ninja"
        tc.generate()

        deps = CMakeDeps(self)
        deps.generate()

    def build(self):
        cmake = CMake(self)
        cmake.configure()
        cmake.build()
        if not self.conf.get("tools.build:skip_test", default=False):
            cmake.ctest(["--output-on-failure"])

    def package(self):
        cmake = CMake(self)
        cmake.install()

        copy(self, "LICENSE",
             dst=Path(self.package_folder) / "licenses",
             src=self.source_folder)
        copy(self, "NOTICE",
             dst=Path(self.package_folder) / "licenses",
             src=self.source_folder)

    def package_info(self):
        # DISABLE Conan's config file generation
        self.cpp_info.set_property("cmake_find_mode", "none")
        # Tell CMake to include this directory in its search path
        self.cpp_info.builddirs.append("lib/cmake")
