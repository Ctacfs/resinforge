find_package(GTest 1.12 CONFIG QUIET)
if(NOT GTest_FOUND)
    include(FetchContent)
    FetchContent_Declare(googletest
        URL https://github.com/google/googletest/releases/download/v1.17.0/googletest-1.17.0.tar.gz
        DOWNLOAD_EXTRACT_TIMESTAMP ON)
    set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
    set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
    FetchContent_MakeAvailable(googletest)
endif()

add_executable(resinforge_core_tests
    mesh_generators.hpp
    mesh_test.cpp
    stl_binary_test.cpp
    stl_ascii_test.cpp
    stl_perf_test.cpp
    camera_test.cpp
)
target_link_libraries(resinforge_core_tests PRIVATE resinforge::core resinforge::settings GTest::gtest_main)

include(GoogleTest)
gtest_discover_tests(resinforge_core_tests DISCOVERY_MODE PRE_TEST)
