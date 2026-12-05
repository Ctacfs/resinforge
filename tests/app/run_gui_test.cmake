# Runs one GUI smoke test. Inputs: APP, GENMESH, MODE (grab | zoom | bad-file), WORKDIR.

file(REMOVE_RECURSE "${WORKDIR}")
file(MAKE_DIRECTORY "${WORKDIR}")

function(run_app)
    execute_process(COMMAND "${APP}" ${ARGN}
        WORKING_DIRECTORY "${WORKDIR}"
        RESULT_VARIABLE rc
        OUTPUT_VARIABLE out
        ERROR_VARIABLE err
        TIMEOUT 90)
    message("${out}${err}")
    set(app_rc "${rc}" PARENT_SCOPE)
endfunction()

function(make_sphere path)
    execute_process(COMMAND "${GENMESH}" 50000 "${path}" RESULT_VARIABLE rc)
    if(NOT rc EQUAL 0)
        message(FATAL_ERROR "resinforge_genmesh failed: ${rc}")
    endif()
endfunction()

function(expect_png path)
    if(NOT EXISTS "${path}")
        message(FATAL_ERROR "screenshot ${path} was not written")
    endif()
    file(SIZE "${path}" size)
    if(size LESS 1000)
        message(FATAL_ERROR "screenshot ${path} is suspiciously small (${size} bytes)")
    endif()
endfunction()

if(MODE STREQUAL "grab")
    make_sphere("${WORKDIR}/sphere.stl")
    run_app(--grab "${WORKDIR}/shot.png" "${WORKDIR}/sphere.stl")
    if(NOT app_rc EQUAL 0)
        message(FATAL_ERROR "app exited with ${app_rc}")
    endif()
    expect_png("${WORKDIR}/shot.png")
elseif(MODE STREQUAL "zoom")
    make_sphere("${WORKDIR}/sphere.stl")
    run_app(--self-test-zoom "${WORKDIR}/sphere.stl")
    if(NOT app_rc EQUAL 0)
        message(FATAL_ERROR "zoom self-test failed (exit ${app_rc})")
    endif()
elseif(MODE STREQUAL "bad-file")
    string(REPEAT "this is definitely not an STL file\n" 20 garbage)
    file(WRITE "${WORKDIR}/bad.stl" "${garbage}")
    run_app(--grab "${WORKDIR}/shot.png" "${WORKDIR}/bad.stl")
    if(NOT app_rc EQUAL 0)
        message(FATAL_ERROR "app did not survive a bad file (exit ${app_rc})")
    endif()
    expect_png("${WORKDIR}/shot.png")
else()
    message(FATAL_ERROR "unknown MODE '${MODE}'")
endif()
