cmake_minimum_required(VERSION 3.24)

project(ORStudioPro
    VERSION 1.0.0
    DESCRIPTION "OR Studio Pro - AI-Powered Professional Video Editing Software"
    LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    add_compile_options(-Wall -Wextra -Wpedantic)
elseif(MSVC)
    add_compile_options(/W4 /permissive- /utf-8)
endif()

find_package(Qt6 6.5 REQUIRED COMPONENTS
    Core
    Gui
    Qml
    Quick
    QuickControls2
    QuickLayouts
    QuickDialogs2
    Multimedia
    Sql
    Svg
    Concurrent
    Network
    Test
)

qt_standard_project_setup()

# --- core library ---
add_library(or_core STATIC
    core/AppInfo.h
    core/RationalTime.h
    core/Logger.h
    core/Logger.cpp
    core/Settings.h
    core/Settings.cpp
    core/CommandStack.h
    core/CommandStack.cpp
    core/HardwareInfo.h
    core/HardwareInfo.cpp
)
target_include_directories(or_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(or_core PUBLIC Qt6::Core Qt6::Gui)
if(WIN32)
    target_link_libraries(or_core PUBLIC dxgi advapi32)
endif()

# --- render library ---
add_library(or_render STATIC
    render/ComPtr.h
    render/IRenderBackend.h
    render/D3D11Backend.h
    render/D3D11Backend.cpp
)
target_include_directories(or_render PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(or_render PUBLIC or_core Qt6::Core)
if(WIN32)
    target_link_libraries(or_render PUBLIC d3d11 dxgi d3dcompiler ole32)
endif()

# --- storage library ---
add_library(or_storage STATIC
    storage/StorageDb.h
    storage/StorageDb.cpp
)
target_include_directories(or_storage PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(or_storage PUBLIC or_core Qt6::Core Qt6::Sql)

# --- timeline library ---
add_library(or_timeline STATIC
    timeline/TimelineTypes.h
    timeline/TimelineTypes.cpp
    timeline/TimelineModel.h
    timeline/TimelineModel.cpp
)
target_include_directories(or_timeline PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(or_timeline PUBLIC or_core Qt6::Core)

# --- project library ---
add_library(or_project STATIC
    project/ProjectModel.h
    project/ProjectModel.cpp
)
target_include_directories(or_project PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(or_project PUBLIC or_core or_storage or_timeline Qt6::Core)

# --- media library ---
add_library(or_media STATIC
    media/MediaManager.h
    media/MediaManager.cpp
)
target_include_directories(or_media PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(or_media PUBLIC or_core or_storage or_timeline or_project Qt6::Core Qt6::Concurrent)

# --- effects library ---
add_library(or_effects STATIC
    effects/EffectRegistry.h
    effects/EffectRegistry.cpp
)
target_include_directories(or_effects PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(or_effects PUBLIC or_core Qt6::Core)

# --- color library ---
add_library(or_color STATIC
    color/ColorEngine.h
    color/ColorEngine.cpp
)
target_include_directories(or_color PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(or_color PUBLIC or_core or_media Qt6::Core Qt6::Gui)

# --- motion library ---
add_library(or_motion STATIC
    motion/SubtitleCodec.h
    motion/SubtitleCodec.cpp
)
target_include_directories(or_motion PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(or_motion PUBLIC or_core or_timeline or_media Qt6::Core Qt6::Gui Qt6::Svg)

# --- playback library ---
add_library(or_playback STATIC
    playback/PlaybackController.h
    playback/PlaybackController.cpp
)
target_include_directories(or_playback PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(or_playback PUBLIC or_core or_render or_timeline or_project or_media or_effects or_color Qt6::Core Qt6::Gui Qt6::Concurrent)

# --- audio library ---
add_library(or_audio STATIC
    audio/AudioEngine.h
    audio/AudioEngine.cpp
)
target_include_directories(or_audio PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(or_audio PUBLIC or_core or_timeline or_media or_playback Qt6::Core Qt6::Multimedia)
if(WIN32)
    target_link_libraries(or_audio PUBLIC ole32 uuid)
endif()

# --- ai library ---
add_library(or_ai STATIC
    ai/AiAnalyzer.h
    ai/AiAnalyzer.cpp
)
target_include_directories(or_ai PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(or_ai PUBLIC or_core or_timeline Qt6::Core Qt6::Concurrent)

# --- agent library ---
add_library(or_agent STATIC
    agent/AppControlApi.h
    agent/AppControlApi.cpp
    agent/AgentTerminalManager.h
    agent/AgentTerminalManager.cpp
)
target_include_directories(or_agent PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(or_agent PUBLIC or_core or_project or_timeline or_media or_playback or_effects or_ai Qt6::Core Qt6::Network)

# --- export library ---
add_library(or_export STATIC
    export/ExportEngine.h
    export/ExportEngine.cpp
)
target_include_directories(or_export PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(or_export PUBLIC or_core or_project or_timeline or_media or_effects or_motion or_audio Qt6::Core Qt6::Gui)

# --- executable ---
set(APP_RESOURCES resources/app.qrc)
if(WIN32)
    list(APPEND APP_RESOURCES resources/app.rc)
endif()

qt_add_executable(ORStudioPro
    WIN32
    app/main.cpp
    ${APP_RESOURCES}
)

target_include_directories(ORStudioPro PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(ORStudioPro PRIVATE
    or_core
    or_render
    or_storage
    or_timeline
    or_project
    or_media
    or_effects
    or_color
    or_motion
    or_playback
    or_audio
    or_ai
    or_agent
    or_export
    Qt6::Core
    Qt6::Gui
    Qt6::Qml
    Qt6::Quick
    Qt6::QuickControls2
    Qt6::QuickLayouts
    Qt6::QuickDialogs2
    Qt6::Multimedia
    Qt6::Sql
    Qt6::Svg
    Qt6::Concurrent
    Qt6::Network
)

set_target_properties(ORStudioPro PROPERTIES
    OUTPUT_NAME "ORStudioPro"
)

if(WIN32 AND MINGW)
    target_link_options(ORStudioPro PRIVATE -mwindows)
endif()

# --- tests ---
enable_testing()

qt_add_executable(or_foundation_tests
    tests/FoundationTests.cpp
)
target_include_directories(or_foundation_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(or_foundation_tests PRIVATE
    or_core
    or_render
    or_storage
    or_timeline
    or_project
    or_media
    or_effects
    or_color
    or_motion
    or_playback
    or_audio
    or_ai
    or_agent
    or_export
    Qt6::Core
    Qt6::Gui
    Qt6::Sql
    Qt6::Test
)
target_compile_definitions(or_foundation_tests PRIVATE
    ORSTUDIO_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}"
)
add_test(NAME or_foundation_tests COMMAND or_foundation_tests)
