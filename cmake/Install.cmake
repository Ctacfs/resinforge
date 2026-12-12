# Install layout (`cmake --install`): the executable comes from src/app; desktop integration, icons, metainfo,
# MIME type, license and third-party notices from packaging/.

set(_pkg "${PROJECT_SOURCE_DIR}/packaging")

if(UNIX AND NOT APPLE)
    install(FILES "${_pkg}/linux/${RESINTINKER_APP_ID}.desktop" DESTINATION "${CMAKE_INSTALL_DATADIR}/applications")
    install(FILES "${_pkg}/linux/${RESINTINKER_APP_ID}.metainfo.xml" DESTINATION "${CMAKE_INSTALL_DATADIR}/metainfo")
    install(FILES "${_pkg}/linux/${RESINTINKER_APP_ID}.xml" DESTINATION "${CMAKE_INSTALL_DATADIR}/mime/packages")
    install(FILES "${_pkg}/icons/${RESINTINKER_APP_ID}.svg"
            DESTINATION "${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps")
    # Monochrome icon that desktops tint for the panel and the system theme.
    install(FILES "${_pkg}/icons/${RESINTINKER_APP_ID}-symbolic.svg"
            DESTINATION "${CMAKE_INSTALL_DATADIR}/icons/hicolor/symbolic/apps")
    foreach(size 16 24 32 48 64 128 256 512)
        install(FILES "${_pkg}/icons/${RESINTINKER_APP_ID}-${size}.png"
                DESTINATION "${CMAKE_INSTALL_DATADIR}/icons/hicolor/${size}x${size}/apps"
                RENAME "${RESINTINKER_APP_ID}.png")
    endforeach()
    install(FILES "${PROJECT_SOURCE_DIR}/LICENSE" "${_pkg}/THIRD-PARTY-NOTICES.txt"
            DESTINATION "${CMAKE_INSTALL_DATADIR}/licenses/resintinker")
elseif(WIN32)
    # Next to the executable, as in the deployed folder.
    install(FILES "${PROJECT_SOURCE_DIR}/LICENSE" "${_pkg}/THIRD-PARTY-NOTICES.txt" DESTINATION "${CMAKE_INSTALL_BINDIR}")
endif()
