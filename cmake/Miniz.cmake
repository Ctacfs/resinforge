# miniz (MIT): ZIP reading/writing for project files. Fetched (pinned by hash); compiled as an internal
# static library without the project's warning flags.
include(FetchContent)
enable_language(C)
FetchContent_Declare(miniz
    URL https://github.com/richgel999/miniz/releases/download/3.1.2/miniz-3.1.2.zip
    URL_HASH SHA256=f0446d863f9c19926ad9483c523fdc42e42b8d4a6a431d27e09d49c79a140d9a
    DOWNLOAD_EXTRACT_TIMESTAMP ON)
FetchContent_MakeAvailable(miniz)
if(NOT TARGET resintinker_miniz)
    add_library(resintinker_miniz STATIC ${miniz_SOURCE_DIR}/miniz.c)
    target_include_directories(resintinker_miniz SYSTEM PUBLIC ${miniz_SOURCE_DIR})
    set_target_properties(resintinker_miniz PROPERTIES POSITION_INDEPENDENT_CODE ON)
    target_compile_definitions(resintinker_miniz PUBLIC MINIZ_NO_ZLIB_COMPATIBLE_NAMES)
endif()
