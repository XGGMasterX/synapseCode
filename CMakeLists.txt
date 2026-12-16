cmake_minimum_required(VERSION 3.24)
project(synapseCode VERSION 0.0.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(SYNAPSE_BUILD_GUI "Build the Dear ImGui desktop editor" ON)
option(SYNAPSE_BUILD_CLI "Build the headless CLI executable" ON)
option(SYNAPSE_BUILD_TESTS "Build the automated test suite" ON)

include(cmake/Dependencies.cmake)

set(SYNAPSE_CORE_PLATFORM_SOURCES
    src/core/platform/PlatformUtils.cpp
)
if(WIN32)
    list(APPEND SYNAPSE_CORE_PLATFORM_SOURCES
        src/core/filesystem/Win32DirectoryWatcher.cpp
        src/core/process/Win32ProcessRunner.cpp
        src/core/ipc/Win32NamedPipeIpc.cpp
    )
else()
    list(APPEND SYNAPSE_CORE_PLATFORM_SOURCES
        src/core/filesystem/InotifyDirectoryWatcher.cpp
        src/core/process/PosixProcessRunner.cpp
        src/core/ipc/UnixSocketIpc.cpp
    )
endif()

add_library(synapse_core STATIC
    ${SYNAPSE_CORE_PLATFORM_SOURCES}
    src/core/config/UserPreferencesService.cpp
    src/core/events/EventBus.cpp
    src/core/filesystem/LocalFileSystem.cpp
    src/core/i18n/JsonLocalizationService.cpp
    src/core/diff/LineDiffEngine.cpp
    src/core/diff/AgentChangeReviewService.cpp
    src/core/git/GitCliService.cpp
    src/core/github/GhCliGitHubService.cpp
    src/core/build/ToolchainDetectors.cpp
    src/core/build/BuildRunners.cpp
    src/core/build/AsyncBuildService.cpp
    src/core/ipc/MainThreadDispatcher.cpp
    src/core/theme/JsonThemeService.cpp
    src/core/plugins/PluginManager.cpp
    src/core/editor/Document.cpp
    src/core/editor/CommandHistory.cpp
    src/core/editor/EditorService.cpp
    src/core/syntax/SyntaxTokenizerRegistry.cpp
    src/core/project/ProjectMetadata.cpp
    src/core/project/CMakeProjectAnalyzer.cpp
    src/core/project/GradleProjectAnalyzer.cpp
    src/core/project/ProjectAnalyzerRegistry.cpp
    src/core/project/ProjectScaffolderService.cpp
    src/core/project/WorkspaceConfig.cpp
    src/core/project/WorkspaceService.cpp
    src/core/ax/AgentToolRegistry.cpp
    src/core/ax/BuiltInAgentTools.cpp
    src/core/ax/CliBridgeAgentProvider.cpp
)

target_include_directories(synapse_core PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_link_libraries(synapse_core PUBLIC
    nlohmann_json::nlohmann_json
)
if(NOT WIN32)
    target_link_libraries(synapse_core PUBLIC ${CMAKE_DL_LIBS})
endif()

if(WIN32)
    target_compile_definitions(synapse_core PUBLIC
        WIN32_LEAN_AND_MEAN
        NOMINMAX
        _CRT_SECURE_NO_WARNINGS
    )
endif()

if(MSVC)
    target_compile_options(synapse_core PRIVATE /W4 /utf-8)
elseif(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(synapse_core PRIVATE -Wall -Wextra -Wpedantic)
endif()

add_library(synapse_cli_lib STATIC
    src/cli/CliDispatcher.cpp
)

target_include_directories(synapse_cli_lib PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_link_libraries(synapse_cli_lib PUBLIC
    synapse_core
)

if(MSVC)
    target_compile_options(synapse_cli_lib PRIVATE /W4 /utf-8)
elseif(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(synapse_cli_lib PRIVATE -Wall -Wextra -Wpedantic)
endif()

if(SYNAPSE_BUILD_CLI)
    add_executable(synapse-cli
        src/cli/main.cpp
    )
    target_link_libraries(synapse-cli PRIVATE synapse_cli_lib)
    if(MSVC)
        target_compile_options(synapse-cli PRIVATE /W4 /utf-8)
    elseif(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(synapse-cli PRIVATE -Wall -Wextra -Wpedantic)
    endif()
endif()

if(SYNAPSE_BUILD_GUI)
    set(SYNAPSE_GUI_EXTRA_SOURCES "")
    if(WIN32 AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/packaging/windows/synapsecode.rc")
        list(APPEND SYNAPSE_GUI_EXTRA_SOURCES packaging/windows/synapsecode.rc)
    endif()

    add_executable(synapsecode
        ${SYNAPSE_GUI_EXTRA_SOURCES}
        src/ui/theme/ThemeEngine.cpp
        src/ui/widgets/BoxWidgets.cpp
        src/ui/widgets/CodeEditorWidget.cpp
        src/ui/widgets/FolderPickerModal.cpp
        src/ui/layout/ResponsiveLayout.cpp
        src/ui/views/TopBarView.cpp
        src/ui/views/ActivityBarView.cpp
        src/ui/views/ExplorerView.cpp
        src/ui/views/SearchView.cpp
        src/ui/views/SourceControlView.cpp
        src/ui/views/CodeEditorView.cpp
        src/ui/views/ProjectInspectorView.cpp
        src/ui/views/BottomPanelView.cpp
        src/ui/views/AxAssistantView.cpp
        src/ui/views/StatusBarView.cpp
        src/ui/views/ThemeSettingsView.cpp
        src/ui/views/MainMenuView.cpp
        src/ui/app/WindowHost.cpp
        src/ui/app/EditorApplication.cpp
        src/ui/main.cpp
    )

    target_include_directories(synapsecode PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/include
    )

    target_link_libraries(synapsecode PRIVATE
        synapse_core
        synapse_cli_lib
        imgui_backend
    )

    if(MSVC)
        target_compile_options(synapsecode PRIVATE /W4 /utf-8)
        set_target_properties(synapsecode PROPERTIES
            WIN32_EXECUTABLE TRUE
            LINK_FLAGS "/ENTRY:mainCRTStartup"
        )
    elseif(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(synapsecode PRIVATE -Wall -Wextra -Wpedantic)
    endif()
endif()

add_custom_target(synapse_copy_resources ALL
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        ${CMAKE_CURRENT_SOURCE_DIR}/resources
        ${CMAKE_BINARY_DIR}/resources
)

if(SYNAPSE_BUILD_CLI)
    add_dependencies(synapse-cli synapse_copy_resources)
endif()
if(SYNAPSE_BUILD_GUI)
    add_dependencies(synapsecode synapse_copy_resources)
endif()

if(SYNAPSE_BUILD_TESTS AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/.local/tests/CMakeLists.txt")
    enable_testing()
    add_subdirectory(.local/tests)
endif()

include(cmake/Packaging.cmake)
