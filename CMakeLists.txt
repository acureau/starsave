cmake_minimum_required(VERSION 3.20)
project(starsave VERSION 1.0 LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTORCC ON)
find_package(Qt6 REQUIRED COMPONENTS Widgets)
find_package(nlohmann_json REQUIRED)

add_library(starsave_core STATIC
    src/save.cpp
    src/json_utils.cpp
    src/inventory.cpp
    src/game_discovery.cpp
    src/assets.cpp
    src/asset_images.cpp
    src/item_generation.cpp
    src/character_preview.cpp
)
target_include_directories(starsave_core PUBLIC src)
target_link_libraries(starsave_core PUBLIC Qt6::Widgets nlohmann_json::nlohmann_json)
if(MSVC)
    add_compile_options(/utf-8)
    target_compile_options(starsave_core PRIVATE /W4 /utf-8)
else()
    target_compile_options(starsave_core PRIVATE -Wall -Wextra -Wpedantic)
endif()

add_library(starsave_editor STATIC
    src/editor.cpp
    src/editor_files.cpp
    src/editor_inventory.cpp
    src/editor_tools.cpp
    src/ui/character_panel.cpp
    src/ui/inventory_panel.cpp
    src/ui/widgets.cpp
    src/ui/dialogs.cpp
    src/ui/asset_browser.cpp
    src/ui/item_dialog.cpp
    src/ui/appearance_dialog.cpp
    src/ui/progression_dialogs.cpp
    src/ui/world_dialogs.cpp
    src/ui/save_fields_dialog.cpp
)
set_target_properties(starsave_editor PROPERTIES AUTOMOC ON)
target_link_libraries(starsave_editor PUBLIC starsave_core)
if(MSVC)
    target_compile_options(starsave_editor PRIVATE /W4)
else()
    target_compile_options(starsave_editor PRIVATE -Wall -Wextra -Wpedantic)
endif()

qt_add_executable(starsave src/main.cpp resources/icons.qrc)
target_link_libraries(starsave PRIVATE starsave_editor)
if(WIN32)
    enable_language(RC)
    target_sources(starsave PRIVATE resources/starsave.rc)
    target_include_directories(starsave PRIVATE resources)
    set_target_properties(starsave PROPERTIES WIN32_EXECUTABLE TRUE OUTPUT_NAME Starsave)
elseif(APPLE)
    set_source_files_properties(resources/starsave.icns PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
    target_sources(starsave PRIVATE resources/starsave.icns)
    set_target_properties(starsave PROPERTIES
        MACOSX_BUNDLE TRUE
        OUTPUT_NAME Starsave
        MACOSX_BUNDLE_BUNDLE_NAME Starsave
        MACOSX_BUNDLE_GUI_IDENTIFIER org.starsave.Starsave
        MACOSX_BUNDLE_BUNDLE_VERSION ${PROJECT_VERSION}
        MACOSX_BUNDLE_SHORT_VERSION_STRING ${PROJECT_VERSION}
        MACOSX_BUNDLE_ICON_FILE starsave.icns
    )
endif()
install(TARGETS starsave RUNTIME DESTINATION bin BUNDLE DESTINATION .)

include(CTest)
if(BUILD_TESTING)
    find_package(Qt6 REQUIRED COMPONENTS Test)
    qt_add_executable(starsave_tests
        tests/tests.cpp
        tests/player_fixtures.cpp
        tests/asset_fixtures.cpp
        tests/codec_tests.cpp
        tests/inventory_tests.cpp
        tests/asset_tests.cpp
        tests/ui_test_support.cpp
        tests/ui_tests.cpp
        tests/fixture_ui_tests.cpp
        tests/installed_tests.cpp
        resources/icons.qrc
    )
    target_link_libraries(starsave_tests PRIVATE starsave_editor Qt6::Test)
    if(MSVC)
        target_compile_options(starsave_tests PRIVATE /W4)
    else()
        target_compile_options(starsave_tests PRIVATE -Wall -Wextra -Wpedantic)
    endif()
    target_compile_definitions(starsave_tests PRIVATE STARSAVE_FIXTURE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures")
    foreach(suite codec inventory discovery assets ui fixtures installed)
        add_test(NAME starsave_${suite} COMMAND starsave_tests ${suite})
        set_tests_properties(starsave_${suite} PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 60)
    endforeach()
endif()
if(UNIX AND NOT APPLE)
    install(FILES packaging/linux/starsave.desktop DESTINATION share/applications)
    install(FILES resources/starsave.png DESTINATION share/icons/hicolor/64x64/apps)
endif()
