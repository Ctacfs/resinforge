add_executable(resintinker_genmesh main.cpp)
target_include_directories(resintinker_genmesh PRIVATE ${PROJECT_SOURCE_DIR}/tests/core)
target_link_libraries(resintinker_genmesh PRIVATE resintinker::core resintinker::settings)
