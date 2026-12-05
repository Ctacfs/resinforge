add_library(resinforge_core STATIC
    src/mesh.cpp
    src/stl.cpp
    src/camera.cpp
)
add_library(resinforge::core ALIAS resinforge_core)

target_include_directories(resinforge_core PUBLIC include)
target_link_libraries(resinforge_core PRIVATE resinforge::settings)
target_compile_features(resinforge_core PUBLIC cxx_std_20)
