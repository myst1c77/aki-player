cmake_minimum_required(VERSION 3.22)
project(AkiPlayer VERSION 1.2.0 LANGUAGES CXX)

if(NOT WIN32 AND NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
    message(FATAL_ERROR "Aki Player supports Windows and Linux.")
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_AUTOMOC ON)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
find_package(Qt6 6.6 REQUIRED COMPONENTS Core Gui Quick Qml OpenGL QuickControls2 Widgets LinguistTools)
if(WIN32)
    enable_language(RC)
    set(AKI_MPV_DIR "" CACHE PATH "Directory containing include/mpv and libmpv-2.dll")
    find_path(MPV_INCLUDE_DIR mpv/client.h HINTS "${AKI_MPV_DIR}/include" REQUIRED NO_CMAKE_FIND_ROOT_PATH)
    find_library(MPV_LIB NAMES mpv libmpv mpv-2 HINTS "${AKI_MPV_DIR}" "${AKI_MPV_DIR}/lib"
        REQUIRED NO_CMAKE_FIND_ROOT_PATH)
    add_library(aki-mpv UNKNOWN IMPORTED)
    set_target_properties(aki-mpv PROPERTIES IMPORTED_LOCATION "${MPV_LIB}"
        INTERFACE_INCLUDE_DIRECTORIES "${MPV_INCLUDE_DIR}")
    set(platform_libs aki-mpv shell32 ole32)
    set(data_dir bin/data)
else()
    find_package(Qt6 REQUIRED COMPONENTS DBus)
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(MPV REQUIRED IMPORTED_TARGET mpv>=2.3)
    find_program(FFMPEG ffmpeg REQUIRED)
    find_program(FFPROBE ffprobe REQUIRED)
    set(platform_libs Qt6::DBus PkgConfig::MPV)
    set(data_dir share/aki-player-linux)
endif()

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

set(player_sources app/main.cpp app/player.cpp app/player.h app/surface.cpp app/surface.h app/awake.h app/media.h
    app/software.cpp app/software.h app/exportplan.cpp app/exportplan.h app/exporter.cpp app/exporter.h)
function(aki_target name)
    add_executable(${name} ${player_sources})
    add_dependencies(${name} aki-data)
    target_compile_definitions(${name} PRIVATE AKI_VERSION="${PROJECT_VERSION}" AKI_DATA_DIR="${data_dir}")
    if(WIN32)
        target_sources(${name} PRIVATE packaging/windows/aki.rc)
        target_include_directories(${name} PRIVATE packaging/windows)
        target_compile_definitions(${name} PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX UNICODE _UNICODE)
    endif()
    if(MSVC)
        target_compile_options(${name} PRIVATE $<$<COMPILE_LANGUAGE:CXX>:/W4> $<$<COMPILE_LANGUAGE:CXX>:/utf-8>)
    else()
        target_compile_options(${name} PRIVATE -Wall -Wextra -Wpedantic)
    endif()
    target_link_libraries(${name} PRIVATE Qt6::Core Qt6::Gui Qt6::Quick Qt6::Qml Qt6::OpenGL
        Qt6::QuickControls2 Qt6::Widgets ${platform_libs})
endfunction()

aki_target(aki-player)
if(WIN32)
    set_target_properties(aki-player PROPERTIES WIN32_EXECUTABLE ON OUTPUT_NAME AkiPlayer)
endif()
install(TARGETS aki-player RUNTIME DESTINATION bin)
install(DIRECTORY qml assets DESTINATION "${data_dir}")
install(FILES "${runtime}/aki_ru.qm" DESTINATION "${data_dir}")
if(NOT WIN32)
install(FILES packaging/io.github.myst1c77.AkiPlayer.desktop DESTINATION share/applications)
install(FILES assets/aki.svg DESTINATION share/icons/hicolor/scalable/apps RENAME io.github.myst1c77.AkiPlayer.svg)
install(FILES LICENSE THIRD_PARTY.md DESTINATION share/licenses/aki-player)
install(DIRECTORY LICENSES DESTINATION share/licenses/aki-player)
install(FILES README.md README.ru.md DESTINATION share/doc/aki-player)
install(DIRECTORY docs DESTINATION share/doc/aki-player)

endif()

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
    set_tests_properties(player PROPERTIES TIMEOUT 300)
    add_executable(aki-export-test tests/exports.cpp app/exportplan.cpp app/exportplan.h
                   app/exporter.cpp app/exporter.h app/media.h)
    target_compile_definitions(aki-export-test PRIVATE AKI_TEST=1 NOMINMAX WIN32_LEAN_AND_MEAN
        AKI_DATA_DIR="${data_dir}")
    if(MSVC)
        target_compile_options(aki-export-test PRIVATE /utf-8)
    endif()
    target_link_libraries(aki-export-test PRIVATE Qt6::Core Qt6::Gui)
    add_dependencies(aki-export-test aki-data)
    add_test(NAME exports COMMAND aki-export-test)
    set_tests_properties(exports PROPERTIES TIMEOUT 240)
endif()
