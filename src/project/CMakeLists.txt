find_package(Qt6 6.10 REQUIRED COMPONENTS Core)
include(${PROJECT_SOURCE_DIR}/cmake/Miniz.cmake)

# Project files (.rtproj): ZIP container, project.json, profile checksums. Qt Core only.
add_library(resintinker_project STATIC
    include/resintinker/project/zip.hpp
    src/zip.cpp
    include/resintinker/project/project.hpp
    src/project.cpp
)
add_library(resintinker::project ALIAS resintinker_project)

target_include_directories(resintinker_project PUBLIC include)
target_link_libraries(resintinker_project
    PUBLIC Qt6::Core resintinker::core resintinker::settings_store
    PRIVATE resintinker_miniz resintinker::settings)
