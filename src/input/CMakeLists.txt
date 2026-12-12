find_package(Qt6 6.10 REQUIRED COMPONENTS Core)

add_library(resintinker_input STATIC
    include/resintinker/input/spacemouse.hpp
    src/spacemouse.cpp
    src/nullspacemouse.hpp
)
add_library(resintinker::input ALIAS resintinker_input)

set_target_properties(resintinker_input PROPERTIES AUTOMOC ON)
target_include_directories(resintinker_input PUBLIC include PRIVATE src)
target_link_libraries(resintinker_input PUBLIC Qt6::Core PRIVATE resintinker::settings)

set(RESINTINKER_HAVE_SPNAV OFF)
if(RESINTINKER_WITH_SPNAV AND UNIX AND NOT APPLE)
    find_path(SPNAV_INCLUDE_DIR spnav.h)
    find_library(SPNAV_LIBRARY spnav)
    if(SPNAV_INCLUDE_DIR AND SPNAV_LIBRARY)
        set(RESINTINKER_HAVE_SPNAV ON)
        target_sources(resintinker_input PRIVATE src/spnavspacemouse.cpp src/spnavspacemouse.hpp)
        target_include_directories(resintinker_input PRIVATE ${SPNAV_INCLUDE_DIR})
        target_link_libraries(resintinker_input PRIVATE ${SPNAV_LIBRARY})
        target_compile_definitions(resintinker_input PRIVATE RESINTINKER_HAVE_SPNAV=1)
    endif()
endif()
message(STATUS "ResinTinker: SpaceMouse via libspnav: ${RESINTINKER_HAVE_SPNAV}")
