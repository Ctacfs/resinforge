add_executable(resintinker_core_tests
    mesh_generators.hpp
    mesh_test.cpp
    units_test.cpp
    stl_binary_test.cpp
    stl_ascii_test.cpp
    stl_perf_test.cpp
    camera_test.cpp
    navigation_test.cpp
    placement_test.cpp
    scene_test.cpp
    gizmo_test.cpp
    bvh_test.cpp
    support_test.cpp
    contours_test.cpp
    islands_test.cpp
    markers_test.cpp
    printer_test.cpp
    resin_test.cpp
    slicer_test.cpp
    hollow_test.cpp
    anycubic_test.cpp
    ctb_test.cpp
    thumbnail_test.cpp
)
target_link_libraries(resintinker_core_tests PRIVATE resintinker::core resintinker::settings GTest::gtest_main)

gtest_discover_tests(resintinker_core_tests DISCOVERY_MODE PRE_TEST)
