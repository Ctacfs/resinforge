add_executable(resinforge_genmesh main.cpp)
target_include_directories(resinforge_genmesh PRIVATE ${PROJECT_SOURCE_DIR}/tests/core)
target_link_libraries(resinforge_genmesh PRIVATE resinforge::core resinforge::settings)
