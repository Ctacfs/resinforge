cmake_minimum_required(VERSION 3.24)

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
# Pre-release suffix shown with the version: "-dev" for local and CI builds, the tag's suffix ("-alpha.1") for
# release builds, empty for a final release. The numeric version above stays the source of truth.
set(RESINFORGE_VERSION_SUFFIX "-dev" CACHE STRING "Version suffix (e.g. -alpha.1; empty for a release)")
set(RESINFORGE_FULL_VERSION "${PROJECT_VERSION}${RESINFORGE_VERSION_SUFFIX}")
set(RESINFORGE_APP_ID "io.github.ResinForge.ResinForge")
message(STATUS "ResinForge version: ${RESINFORGE_FULL_VERSION}")

include(GNUInstallDirs)

include(cmake/CompilerSettings.cmake)

add_subdirectory(src/core)
add_subdirectory(src/input)
add_subdirectory(src/settings)
add_subdirectory(src/project)
add_subdirectory(src/app)
include(cmake/Install.cmake)

if(RESINFORGE_BUILD_TESTS)
    enable_testing()
    include(cmake/GoogleTest.cmake)
    add_subdirectory(tests/core)
    add_subdirectory(tests/settings)
    add_subdirectory(tests/project)
    add_subdirectory(tools/genmesh)
    if(RESINFORGE_GUI_TESTS)
        add_subdirectory(tests/app)
    endif()
endif()
