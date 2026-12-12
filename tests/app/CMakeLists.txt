# GUI smoke tests: run the real application on a generated mesh. Enabled with RESINTINKER_GUI_TESTS=ON.
# They need a display; in CI they run under Xvfb with software OpenGL.

foreach(mode grab home zoom zoom-center bad-file prefs transform scene gizmo printers resins slice project supports view viewport-tools panels auto-slice export-checks support-editing tree-supports hollow)
    add_test(NAME gui.${mode}
        COMMAND ${CMAKE_COMMAND}
            -DAPP=$<TARGET_FILE:resintinker>
            -DGENMESH=$<TARGET_FILE:resintinker_genmesh>
            -DMODE=${mode}
            -DWORKDIR=${CMAKE_CURRENT_BINARY_DIR}/${mode}
            -P ${CMAKE_CURRENT_SOURCE_DIR}/run_gui_test.cmake)
    set_tests_properties(gui.${mode} PROPERTIES
        LABELS gui
        TIMEOUT 900
        ENVIRONMENT "QT_FORCE_STDERR_LOGGING=1;ASAN_OPTIONS=detect_leaks=0")
endforeach()
