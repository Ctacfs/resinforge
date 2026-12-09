find_package(Qt6 6.10 REQUIRED COMPONENTS Core)
include(${PROJECT_SOURCE_DIR}/cmake/Miniz.cmake)

# Project files (.rfproj): ZIP container, project.json, profile checksums. Qt Core only.
add_library(resinforge_project STATIC
    include/resinforge/project/zip.hpp
    src/zip.cpp
    include/resinforge/project/project.hpp
    src/project.cpp
)
add_library(resinforge::project ALIAS resinforge_project)

target_include_directories(resinforge_project PUBLIC include)
target_link_libraries(resinforge_project
    PUBLIC Qt6::Core resinforge::core resinforge::settings_store
    PRIVATE resinforge_miniz resinforge::settings)
