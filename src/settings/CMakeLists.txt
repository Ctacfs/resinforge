find_package(Qt6 6.10 REQUIRED COMPONENTS Core)

add_library(resinforge_settingsstore STATIC
    include/resinforge/settings/settingsstore.hpp
    src/settingsstore.cpp
    include/resinforge/settings/profilestore.hpp
    src/profilestore.cpp
    include/resinforge/settings/printerprofilestore.hpp
    src/printerprofilestore.cpp
    include/resinforge/settings/resinprofilestore.hpp
    src/resinprofilestore.cpp
    include/resinforge/settings/supportprofilestore.hpp
    src/supportprofilestore.cpp
)
add_library(resinforge::settings_store ALIAS resinforge_settingsstore)

target_include_directories(resinforge_settingsstore PUBLIC include)
target_link_libraries(resinforge_settingsstore PUBLIC Qt6::Core resinforge::core PRIVATE resinforge::settings)
