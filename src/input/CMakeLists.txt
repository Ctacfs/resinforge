find_package(Qt6 6.10 REQUIRED COMPONENTS Core)

add_library(resinforge_input STATIC
    include/resinforge/input/spacemouse.hpp
    src/spacemouse.cpp
    src/nullspacemouse.hpp
)
add_library(resinforge::input ALIAS resinforge_input)

set_target_properties(resinforge_input PROPERTIES AUTOMOC ON)
target_include_directories(resinforge_input PUBLIC include PRIVATE src)
target_link_libraries(resinforge_input PUBLIC Qt6::Core PRIVATE resinforge::settings)

set(RESINFORGE_HAVE_SPNAV OFF)
if(RESINFORGE_WITH_SPNAV AND UNIX AND NOT APPLE)
    find_path(SPNAV_INCLUDE_DIR spnav.h)
    find_library(SPNAV_LIBRARY spnav)
    if(SPNAV_INCLUDE_DIR AND SPNAV_LIBRARY)
        set(RESINFORGE_HAVE_SPNAV ON)
        target_sources(resinforge_input PRIVATE src/spnavspacemouse.cpp src/spnavspacemouse.hpp)
        target_include_directories(resinforge_input PRIVATE ${SPNAV_INCLUDE_DIR})
        target_link_libraries(resinforge_input PRIVATE ${SPNAV_LIBRARY})
        target_compile_definitions(resinforge_input PRIVATE RESINFORGE_HAVE_SPNAV=1)
    endif()
endif()
message(STATUS "ResinForge: SpaceMouse via libspnav: ${RESINFORGE_HAVE_SPNAV}")
