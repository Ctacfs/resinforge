cmake_minimum_required(VERSION 3.24)

# std::from_chars for floating point needs macOS 13.3+ in libc++.
if(APPLE AND NOT CMAKE_OSX_DEPLOYMENT_TARGET)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "13.3" CACHE STRING "Minimum macOS version")
endif()

project(ResinForge
    VERSION 0.1.0
    DESCRIPTION "Fast, no-nonsense open-source slicer for MSLA resin 3D printers"
    LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(RESINFORGE_BUILD_TESTS "Build unit tests and tools" ON)
option(RESINFORGE_WITH_SPNAV "Enable SpaceMouse support via libspnav (Linux)" ON)
option(RESINFORGE_SANITIZERS "Build with AddressSanitizer and UBSan" OFF)
option(RESINFORGE_WARNINGS_AS_ERRORS "Treat compiler warnings as errors" OFF)
option(RESINFORGE_GUI_TESTS "Add GUI smoke tests to CTest (they open windows; needs a display or Xvfb)" OFF)

include(cmake/CompilerSettings.cmake)

add_subdirectory(src/core)
add_subdirectory(src/input)
add_subdirectory(src/app)

if(RESINFORGE_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests/core)
    add_subdirectory(tools/genmesh)
    if(RESINFORGE_GUI_TESTS)
        add_subdirectory(tests/app)
    endif()
endif()
