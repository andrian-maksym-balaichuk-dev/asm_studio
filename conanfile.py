from conan import ConanFile
from conan.tools.cmake import CMake, CMakeDeps, CMakeToolchain, cmake_layout


class AsmStudioConan(ConanFile):
    name = "asmstudio"
    version = "0.1.0"
    package_type = "library"

    license = "MIT"
    url = "https://github.com/andrian-maksym-balaichuk-dev/asm_studio"
    description = "Compiler playground: optimize, simulate and inspect a small IR."
    topics = ("cpp", "compiler", "ir")

    settings = "os", "arch", "compiler", "build_type"
    options = {"shared": [True, False], "fPIC": [True, False], "with_tests": [True, False]}
    default_options = {"shared": False, "fPIC": True, "with_tests": False}

    exports_sources = (
        "CMakeLists.txt",
        "CMakePresets.json",
        "cmake/*",
        "include/*",
        "src/*",
        "tests/*",
    )
    implements = ["auto_shared_fpic"]

    def layout(self):
        cmake_layout(self)

    def build_requirements(self):
        if self.options.with_tests:
            self.test_requires("gtest/1.17.0")

    def generate(self):
        toolchain = CMakeToolchain(self)
        toolchain.variables["ASMSTUDIO_BUILD_TESTS"] = self.options.with_tests
        toolchain.variables["BUILD_TESTING"] = self.options.with_tests
        # apps/ and benchmarks/ are not exported with the recipe.
        toolchain.variables["ASMSTUDIO_BUILD_APPS"] = False
        toolchain.variables["ASMSTUDIO_BUILD_BENCHMARKS"] = False
        toolchain.generate()

        dependencies = CMakeDeps(self)
        dependencies.generate()

    def build(self):
        cmake = CMake(self)
        cmake.configure()
        cmake.build()

    def package(self):
        cmake = CMake(self)
        cmake.install()

    def package_info(self):
        self.cpp_info.set_property("cmake_file_name", "asmstudio")
        self.cpp_info.set_property("cmake_target_name", "asmstudio::asmstudio")
        # Dependents before their dependencies, for the linker.
        modules = ("engine", "analysis", "emit", "sim", "opt", "text", "lang", "dsl", "ir", "support")
        self.cpp_info.libs = [f"asmstudio_{module}" for module in modules]
