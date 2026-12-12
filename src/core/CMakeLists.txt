add_library(resintinker_core STATIC
    src/mesh.cpp
    src/stl.cpp
    src/camera.cpp
    src/thumbnail.cpp
    src/contours.cpp
    src/navigation.cpp
    src/units.cpp
    src/placement.cpp
    src/layout.cpp
    src/scene.cpp
    src/markers.cpp
    src/gizmo.cpp
    src/bvh.cpp
    src/support.cpp
    src/hollow.cpp
    src/printer.cpp
    src/resin.cpp
    src/layerimage.cpp
    src/slicer.cpp
    src/islands.cpp
    src/printstats.cpp
    src/formats/anycubic.cpp
    src/formats/ctb.cpp
    src/formats/registry.cpp
    src/prusa_ini.cpp
)
add_library(resintinker::core ALIAS resintinker_core)

target_include_directories(resintinker_core PUBLIC include)
target_link_libraries(resintinker_core PRIVATE resintinker::settings)
target_compile_features(resintinker_core PUBLIC cxx_std_20)

# Apple's libc++ only provides std::from_chars for floating point on very recent macOS versions.
include(CheckCXXSourceCompiles)
set(CMAKE_REQUIRED_FLAGS "${CMAKE_CXX20_STANDARD_COMPILE_OPTION}")
check_cxx_source_compiles([[
    #include <charconv>
    int main() { float f; const char s[] = "1.5"; return std::from_chars(s, s + 3, f).ec == std::errc{} ? 0 : 1; }
]] RESINTINKER_HAVE_FLOAT_FROM_CHARS)
unset(CMAKE_REQUIRED_FLAGS)
if(RESINTINKER_HAVE_FLOAT_FROM_CHARS)
    target_compile_definitions(resintinker_core PRIVATE RESINTINKER_HAVE_FLOAT_FROM_CHARS=1)
endif()

find_package(Threads REQUIRED)
target_link_libraries(resintinker_core PUBLIC Threads::Threads)
