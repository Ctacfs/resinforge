find_package(Qt6 6.7 REQUIRED COMPONENTS Core)

add_library(resinforge_settingsstore STATIC
    include/resinforge/settings/settingsstore.hpp
    src/settingsstore.cpp
    include/resinforge/settings/printerprofilestore.hpp
    src/printerprofilestore.cpp
)
add_library(resinforge::settings_store ALIAS resinforge_settingsstore)

target_include_directories(resinforge_settingsstore PUBLIC include)
target_link_libraries(resinforge_settingsstore PUBLIC Qt6::Core resinforge::core PRIVATE resinforge::settings)
