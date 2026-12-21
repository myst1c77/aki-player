cmake_minimum_required(VERSION 3.22)
project(AkiPlayer VERSION 1.1.0 LANGUAGES CXX)

if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
    message(FATAL_ERROR "Aki Player currently targets Linux.")
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_AUTOMOC ON)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
find_package(Qt6 6.6 REQUIRED COMPONENTS Core Gui Quick Qml OpenGL QuickControls2 Widgets DBus LinguistTools)
find_package(PkgConfig REQUIRED)
pkg_check_modules(MPV REQUIRED IMPORTED_TARGET mpv>=2.3)
find_program(FFMPEG ffmpeg REQUIRED)
find_program(FFPROBE ffprobe REQUIRED)

set(data_dir share/aki-player-linux)
set(runtime "${CMAKE_BINARY_DIR}/${data_dir}")
add_custom_command(
    OUTPUT "${runtime}/aki_ru.qm"
    COMMAND "${CMAKE_COMMAND}" -E make_directory "${runtime}"
    COMMAND Qt6::lrelease "${CMAKE_CURRENT_SOURCE_DIR}/i18n/aki_ru.ts" -qm "${runtime}/aki_ru.qm"
    DEPENDS i18n/aki_ru.ts
    VERBATIM)
add_custom_target(aki-data ALL
    COMMAND "${CMAKE_COMMAND}" -E copy_directory "${CMAKE_CURRENT_SOURCE_DIR}/assets" "${runtime}/assets"
    COMMAND "${CMAKE_COMMAND}" -E copy_directory "${CMAKE_CURRENT_SOURCE_DIR}/qml" "${runtime}/qml"
    DEPENDS "${runtime}/aki_ru.qm"
    VERBATIM)

set(player_sources app/main.cpp app/player.cpp app/player.h app/surface.cpp app/surface.h app/awake.h)
function(aki_target name)
    add_executable(${name} ${player_sources})
    add_dependencies(${name} aki-data)
    target_compile_definitions(${name} PRIVATE AKI_VERSION="${PROJECT_VERSION}" AKI_DATA_DIR="${data_dir}")
    target_compile_options(${name} PRIVATE -Wall -Wextra -Wpedantic)
    target_link_libraries(${name} PRIVATE Qt6::Core Qt6::Gui Qt6::Quick Qt6::Qml Qt6::OpenGL
        Qt6::QuickControls2 Qt6::Widgets Qt6::DBus PkgConfig::MPV)
endfunction()

aki_target(aki-player)
install(TARGETS aki-player RUNTIME DESTINATION bin)
install(DIRECTORY qml assets DESTINATION "${data_dir}")
install(FILES "${runtime}/aki_ru.qm" DESTINATION "${data_dir}")
install(FILES packaging/io.github.myst1c77.AkiPlayer.desktop DESTINATION share/applications)
install(FILES assets/aki.svg DESTINATION share/icons/hicolor/scalable/apps RENAME io.github.myst1c77.AkiPlayer.svg)
install(FILES LICENSE THIRD_PARTY.md DESTINATION share/licenses/aki-player)
install(DIRECTORY LICENSES DESTINATION share/licenses/aki-player)
install(FILES README.md README.ru.md DESTINATION share/doc/aki-player)
install(DIRECTORY docs DESTINATION share/doc/aki-player)

option(AKI_TESTS "Build GUI integration tests with isolated settings" OFF)
if(AKI_TESTS)
    enable_testing()
    find_package(Qt6 REQUIRED COMPONENTS Test)
    find_package(Python3 REQUIRED COMPONENTS Interpreter)
    aki_target(aki-test)
    target_sources(aki-test PRIVATE tests/gui.cpp)
    target_compile_definitions(aki-test PRIVATE AKI_TEST=1)
    target_link_libraries(aki-test PRIVATE Qt6::Test)
    add_test(NAME player COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/run.py"
        "$<TARGET_FILE:aki-test>")
    set_tests_properties(player PROPERTIES TIMEOUT 210)
endif()
