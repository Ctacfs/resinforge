find_package(Qt6 6.10 REQUIRED COMPONENTS Core)

add_library(resintinker_settingsstore STATIC
    include/resintinker/settings/settingsstore.hpp
    src/settingsstore.cpp
    include/resintinker/settings/profilestore.hpp
    src/profilestore.cpp
    include/resintinker/settings/printerprofilestore.hpp
    src/printerprofilestore.cpp
    include/resintinker/settings/resinprofilestore.hpp
    src/resinprofilestore.cpp
    include/resintinker/settings/supportprofilestore.hpp
    src/supportprofilestore.cpp
    include/resintinker/settings/legacy.hpp
    src/legacy.cpp
)
add_library(resintinker::settings_store ALIAS resintinker_settingsstore)

target_include_directories(resintinker_settingsstore PUBLIC include)
target_link_libraries(resintinker_settingsstore PUBLIC Qt6::Core resintinker::core PRIVATE resintinker::settings)
