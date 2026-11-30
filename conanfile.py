from conan import ConanFile


class Recipe(ConanFile):
    settings = "os", "compiler", "build_type", "arch"
    generators = "CMakeDeps", "CMakeToolchain"

    def requirements(self):
        self.version = 0.1
        self.requires("raylib/6.0")
        self.requires("catch2/3.16.1")
