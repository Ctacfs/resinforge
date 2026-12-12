# QRhi headers (<rhi/qrhi.h>) are semi-public: they live in GuiPrivate and have limited
# compatibility guarantees across Qt minor versions. That is an accepted trade-off (see design.md).
set(QT_NO_PRIVATE_MODULE_WARNING ON)
find_package(Qt6 6.10 REQUIRED COMPONENTS Core Gui Widgets Quick QuickControls2 Concurrent ShaderTools)
# Older Qt defined Qt6::GuiPrivate in the Gui package; newer Qt ships it as a separate package.
if(NOT TARGET Qt6::GuiPrivate)
    find_package(Qt6 REQUIRED COMPONENTS GuiPrivate)
endif()

qt_standard_project_setup(REQUIRES 6.10)
if(QT_KNOWN_POLICY_QTP0004)
    qt_policy(SET QTP0004 NEW)
endif()

qt_add_executable(resintinker
    main.cpp
)

qt_add_qml_module(resintinker
    URI ResinTinker
    VERSION 1.0
    QML_FILES
        qml/Main.qml
        qml/PrinterSelector.qml
        qml/PrinterManager.qml
        qml/SlicePanel.qml
        qml/SupportPanel.qml
        qml/HollowPanel.qml
        qml/PerfOverlay.qml
        qml/ErrorBanner.qml
        qml/AboutDialog.qml
        qml/PreferencesWindow.qml
        qml/SpaceMousePage.qml
        qml/MousePage.qml
        qml/ModelsPage.qml
        qml/ProjectPage.qml
        qml/UnitsPage.qml
        qml/HomeScreen.qml
        qml/HomeCard.qml
        qml/ToolsPage.qml
        qml/FactorSlider.qml
        qml/AxisIndicator.qml
        qml/NumberField.qml
        qml/PanelSection.qml
        qml/AxisLabel.qml
        qml/TransformPanel.qml
        qml/InfoBanner.qml
        qml/SegmentButton.qml
        qml/ScenePanel.qml
        qml/ViewBlock.qml
        qml/LayerRangeSlider.qml
        qml/ViewCube.qml
        qml/SidePanel.qml
        qml/LayerRulers.qml
        qml/NavigationPage.qml
    SOURCES
        viewportitem.h viewportitem.cpp
        viewportrenderer.h viewportrenderer.cpp
        preferences.h preferences.cpp
        scenecontroller.h scenecontroller.cpp
        transformcontroller.h transformcontroller.cpp
        printercontroller.h printercontroller.cpp
        resincontroller.h resincontroller.cpp
        slicecontroller.h slicecontroller.cpp
        previews.h previews.cpp
        recentlist.h recentlist.cpp
        homecontroller.h homecontroller.cpp
        externaltools.h externaltools.cpp
        projectcontroller.h projectcontroller.cpp
        supportcontroller.h supportcontroller.cpp
        islandcontroller.h islandcontroller.cpp
        processstats.h processstats.cpp
        hollowcontroller.h hollowcontroller.cpp
        backgroundwork.h
        layerpreviewitem.h layerpreviewitem.cpp
        selftest.h selftest.cpp
)

qt_add_shaders(resintinker "resintinker_shaders"
    PREFIX "/shaders"
    BASE shaders
    FILES
        shaders/mesh.vert
        shaders/mesh.frag
        shaders/pick.frag
        shaders/flat.vert
        shaders/flat.frag
)

target_link_libraries(resintinker PRIVATE
    Qt6::Core Qt6::Gui Qt6::GuiPrivate Qt6::Widgets Qt6::Quick Qt6::QuickControls2 Qt6::Concurrent
    resintinker::core resintinker::input resintinker::settings_store resintinker::project resintinker::settings)
if(WIN32)
    target_link_libraries(resintinker PRIVATE psapi)
endif()

set_target_properties(resintinker PROPERTIES
    WIN32_EXECUTABLE ON
    MACOSX_BUNDLE ON
    OUTPUT_NAME resintinker)

target_compile_definitions(resintinker PRIVATE RESINTINKER_VERSION="${RESINTINKER_FULL_VERSION}")

# Window icon (all platforms) and, on Windows, the executable's icon and version information.
qt_add_resources(resintinker "app_icon"
    PREFIX "/icons"
    BASE "${PROJECT_SOURCE_DIR}/packaging/icons"
    FILES "${PROJECT_SOURCE_DIR}/packaging/icons/${RESINTINKER_APP_ID}-256.png")
qt_add_resources(resintinker "about"
    PREFIX "/about"
    BASE "${PROJECT_SOURCE_DIR}/packaging"
    FILES "${PROJECT_SOURCE_DIR}/packaging/THIRD-PARTY-NOTICES.txt")
if(WIN32)
    set(RESINTINKER_ICO "${PROJECT_SOURCE_DIR}/packaging/icons/resintinker.ico")
    configure_file("${PROJECT_SOURCE_DIR}/packaging/windows/resintinker.rc.in" "${CMAKE_CURRENT_BINARY_DIR}/resintinker.rc"
                   @ONLY)
    target_sources(resintinker PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/resintinker.rc")
endif()

install(TARGETS resintinker
    RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}"
    BUNDLE DESTINATION .)

if(MSVC)
    # C4702 (unreachable code) is reported inside Qt headers (qmetatype.h, qvariant.h) when compiling the
    # C++ that qmlcachegen generates; /external:W0 does not cover this back-end warning.
    target_compile_options(resintinker PRIVATE /wd4702)
endif()
