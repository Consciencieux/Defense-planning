cmake_minimum_required(VERSION 3.22)
project(Dazhou LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_AUTOMOC ON)
if(MSVC)
    add_compile_options(/utf-8 /permissive-)
endif()
find_package(Qt6 REQUIRED COMPONENTS Widgets Network Svg)
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    qt_standard_project_setup()
endif()
add_library(planner src/structures/Graph.cpp src/algorithms/Dijkstra.cpp
    src/algorithms/MaxSupply.cpp src/algorithms/Kruskal.cpp src/algorithms/Floyd.cpp)
target_include_directories(planner PUBLIC src)
add_library(records src/system/Records.cpp src/system/File.cpp)
target_link_libraries(records PUBLIC planner Qt6::Network)
qt_add_executable(Dazhou MACOSX_BUNDLE WIN32 src/main.cpp
    src/ui/map/Atlas.cpp src/ui/map/AtlasRender.cpp src/ui/Theme.cpp src/ui/Window.cpp src/ui/Login.cpp src/ui/planning/Planning.cpp src/ui/planning/PlanningPanel.cpp src/ui/planning/PlanningMap.cpp src/ui/Manage.cpp
    src/ui/planning/Editing.cpp src/ui/Editor.cpp src/ui/Workspace.h)
file(GLOB artwork CONFIGURE_DEPENDS RELATIVE "${CMAKE_CURRENT_SOURCE_DIR}"
    resources/icons/*.svg resources/terrain/*.png)
qt_add_resources(Dazhou files PREFIX "/" FILES data/atlas.json resources/theme.qss ${artwork})
target_link_libraries(Dazhou PRIVATE records Qt6::Widgets Qt6::Svg)
set_target_properties(Dazhou PROPERTIES MACOSX_BUNDLE_GUI_IDENTIFIER cn.course.dazhou)
if(APPLE)
    set(icon_source "${CMAKE_CURRENT_SOURCE_DIR}/resources/Dazhou.icon")
    set(icon_dir "${CMAKE_CURRENT_BINARY_DIR}/app-icon")
    set(icon_files "${icon_dir}/Assets.car" "${icon_dir}/Dazhou.icns")
    add_custom_command(OUTPUT ${icon_files}
        COMMAND ${CMAKE_COMMAND} -E make_directory "${icon_dir}"
        COMMAND xcrun actool "${icon_source}" --compile "${icon_dir}" --platform macosx
            --target-device mac --minimum-deployment-target 13.0 --app-icon Dazhou
            --output-partial-info-plist "${icon_dir}/icon.plist"
        DEPENDS "${icon_source}/icon.json" "${icon_source}/Assets/map.svg"
        VERBATIM)
    target_sources(Dazhou PRIVATE ${icon_files})
    set_source_files_properties(${icon_files} PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
    execute_process(COMMAND plutil -insert CFBundleIconName -string Dazhou
        -o "${CMAKE_CURRENT_BINARY_DIR}/Info.plist.in" "${Qt6_DIR}/macos/Info.plist.app.in"
        COMMAND_ERROR_IS_FATAL ANY)
    set_target_properties(Dazhou PROPERTIES MACOSX_BUNDLE_ICON_FILE Dazhou
        MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_BINARY_DIR}/Info.plist.in")
elseif(WIN32)
    target_sources(Dazhou PRIVATE resources/icons/app.rc)
    target_include_directories(Dazhou PRIVATE resources/icons)
elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    install(TARGETS Dazhou RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
    install(FILES resources/icons/map.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps RENAME cn.course.dazhou.svg)
    install(FILES resources/cn.course.dazhou.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
    qt_generate_deploy_app_script(TARGET Dazhou OUTPUT_SCRIPT deploy_script)
    install(SCRIPT ${deploy_script})
endif()
include(CTest)
if(BUILD_TESTING)
    add_executable(planning_test tests/planning.cpp)
    target_link_libraries(planning_test PRIVATE planner)
    add_test(NAME planning COMMAND planning_test)
    add_executable(records_test tests/records.cpp)
    qt_add_resources(records_test sample PREFIX "/" FILES data/atlas.json)
    target_link_libraries(records_test PRIVATE records)
    add_test(NAME records COMMAND records_test)
endif()
