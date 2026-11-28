cmake_minimum_required(VERSION 3.20)
project(gameboy-emulator CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)   # <- critical for the editor

include(FetchContent)
FetchContent_Declare(
    catch2
    GIT_REPOSITORY https://github.com/catchorg/Catch2.git
    GIT_TAG        v3.5.2
)
FetchContent_MakeAvailable(catch2)

# Core emulator as a library so both the binary and the tests link to it
add_library(gb_core
    src/cpu/cpu.cpp
    src/cpu/instructions.cpp
    src/memory/memory.cpp
    src/memory/cartridge.cpp
)
target_include_directories(gb_core PUBLIC src)

# The emulator binary
add_executable(gameboy src/main.cpp)
target_link_libraries(gameboy PRIVATE gb_core)

# Test executable
add_executable(cpu_tests tests/cputests.cpp tests/blargg_tests.cpp)
target_compile_definitions(cpu_tests PRIVATE
    GB_ROMS_DIR="${CMAKE_SOURCE_DIR}/roms"   # <-- new
)
target_link_libraries(cpu_tests PRIVATE gb_core Catch2::Catch2WithMain)

enable_testing()
add_test(NAME cpu_tests COMMAND cpu_tests)