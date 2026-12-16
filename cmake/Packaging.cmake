include(GNUInstallDirs)

set(SYNAPSE_PACKAGE_VERSION "${PROJECT_VERSION}" CACHE STRING "Version string used for packaged installers")

file(WRITE "${CMAKE_BINARY_DIR}/VERSION" "${SYNAPSE_PACKAGE_VERSION}\n")

if(WIN32)
    set(CMAKE_INSTALL_SYSTEM_RUNTIME_DESTINATION "${CMAKE_INSTALL_BINDIR}")
    include(InstallRequiredSystemLibraries)
endif()

if(SYNAPSE_BUILD_GUI)
    install(TARGETS synapsecode
        RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    )
endif()

if(SYNAPSE_BUILD_CLI)
    install(TARGETS synapse-cli
        RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    )
endif()

if(WIN32)
    install(DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/resources/
        DESTINATION resources
    )
    install(FILES
        ${CMAKE_CURRENT_SOURCE_DIR}/README.md
        ${CMAKE_BINARY_DIR}/VERSION
        DESTINATION .
    )
else()
    install(DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/resources/
        DESTINATION ${CMAKE_INSTALL_DATADIR}/synapsecode/resources
    )
    install(FILES ${CMAKE_BINARY_DIR}/VERSION
        DESTINATION ${CMAKE_INSTALL_DATADIR}/synapsecode
    )
    install(FILES ${CMAKE_CURRENT_SOURCE_DIR}/packaging/linux/synapsecode.desktop
        DESTINATION ${CMAKE_INSTALL_DATADIR}/applications
    )
    install(FILES ${CMAKE_CURRENT_SOURCE_DIR}/packaging/assets/synapsecode.svg
        DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps
    )
    install(PROGRAMS
        ${CMAKE_CURRENT_SOURCE_DIR}/packaging/linux/install.sh
        ${CMAKE_CURRENT_SOURCE_DIR}/packaging/linux/uninstall.sh
        DESTINATION ${CMAKE_INSTALL_DATADIR}/synapsecode/scripts
    )
    install(FILES ${CMAKE_CURRENT_SOURCE_DIR}/README.md
        DESTINATION ${CMAKE_INSTALL_DOCDIR}
    )
endif()

set(CPACK_PACKAGE_NAME "SynapseCode")
set(CPACK_PACKAGE_VENDOR "XGGMasterX")
set(CPACK_PACKAGE_VERSION "${SYNAPSE_PACKAGE_VERSION}")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "Minimalist C++20 code editor with CLI and AX integration")
set(CPACK_PACKAGE_HOMEPAGE_URL "https://github.com/XGGMasterX/synapseCode")
set(CPACK_PACKAGE_CONTACT "XGGMasterX <noreply@users.noreply.github.com>")
set(CPACK_PACKAGE_INSTALL_DIRECTORY "SynapseCode")
set(CPACK_RESOURCE_FILE_README "${CMAKE_CURRENT_SOURCE_DIR}/README.md")
set(CPACK_STRIP_FILES TRUE)

if(WIN32)
    set(CPACK_GENERATOR "NSIS;ZIP")
    set(CPACK_PACKAGE_FILE_NAME "SynapseCode-${SYNAPSE_PACKAGE_VERSION}-win64")
    set(CPACK_PACKAGE_INSTALL_REGISTRY_KEY "SynapseCode")
    set(CPACK_PACKAGE_EXECUTABLES "synapsecode" "SynapseCode")
    set(CPACK_CREATE_DESKTOP_LINKS "synapsecode")
    set(CPACK_NSIS_DISPLAY_NAME "SynapseCode")
    set(CPACK_NSIS_PACKAGE_NAME "SynapseCode")
    set(CPACK_NSIS_MODIFY_PATH ON)
    set(CPACK_NSIS_ENABLE_UNINSTALL_BEFORE_INSTALL OFF)
    set(CPACK_NSIS_URL_INFO_ABOUT "https://github.com/XGGMasterX/synapseCode")
    set(CPACK_NSIS_HELP_LINK "https://github.com/XGGMasterX/synapseCode")
    set(CPACK_NSIS_EXTRA_PREINSTALL_COMMANDS
        "ReadRegStr $R0 SHCTX \"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\SynapseCode\" \"DisplayVersion\"\n  StrCmp $R0 \"\" synapse_fresh_install\n    DetailPrint \"Detected SynapseCode $R0. Updating in-place to ${SYNAPSE_PACKAGE_VERSION}...\"\n  synapse_fresh_install:")
else()
    set(CPACK_GENERATOR "DEB;STGZ")
    set(CPACK_PACKAGE_FILE_NAME "SynapseCode-${SYNAPSE_PACKAGE_VERSION}-linux-${CMAKE_SYSTEM_PROCESSOR}")
    set(CPACK_PACKAGING_INSTALL_PREFIX "/usr")
    set(CPACK_DEBIAN_PACKAGE_NAME "synapsecode")
    set(CPACK_DEBIAN_PACKAGE_MAINTAINER "XGGMasterX <noreply@users.noreply.github.com>")
    set(CPACK_DEBIAN_PACKAGE_SECTION "devel")
    set(CPACK_DEBIAN_PACKAGE_PRIORITY "optional")
    set(CPACK_DEBIAN_PACKAGE_SHLIBDEPS ON)
    set(CPACK_DEBIAN_FILE_NAME "DEB-DEFAULT")
    set(CPACK_DEBIAN_PACKAGE_CONTROL_EXTRA "${CMAKE_CURRENT_SOURCE_DIR}/packaging/linux/postinst")
    set(CPACK_DEBIAN_PACKAGE_DESCRIPTION
        "SynapseCode provides a box-based Dear ImGui workbench, CMake/Gradle project intelligence, Git/GitHub integration, inline agent diff review, and a headless CLI/AX interface.")
endif()

include(CPack)
