cmake_minimum_required(VERSION 3.20)
project(arcade_lines_port VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_executable(arcade-lines
    src/main.cpp
    src/app.cpp
    src/assets.cpp
    src/audio.cpp
    src/blowfish.cpp
    src/board_renderer.cpp
    src/dialogs.cpp
    src/game.cpp
    src/hints.cpp
    src/level.cpp
    src/menu_ui.cpp
    src/persistence.cpp
    src/ui_draw.cpp
)

target_include_directories(arcade-lines PRIVATE src)

find_package(PkgConfig QUIET)
if(PkgConfig_FOUND)
    pkg_check_modules(SDL3 REQUIRED IMPORTED_TARGET sdl3)
    pkg_check_modules(SDL3TTF REQUIRED IMPORTED_TARGET sdl3-ttf)
    pkg_check_modules(OPENMPT REQUIRED IMPORTED_TARGET libopenmpt)
    pkg_check_modules(VORBIS REQUIRED IMPORTED_TARGET vorbisfile vorbis ogg)
    target_link_libraries(arcade-lines PRIVATE
        PkgConfig::SDL3
        PkgConfig::SDL3TTF
        PkgConfig::OPENMPT
        PkgConfig::VORBIS
    )
else()
    find_package(SDL3 CONFIG REQUIRED)
    find_package(SDL3_ttf CONFIG REQUIRED)
    find_package(libopenmpt CONFIG REQUIRED)
    find_package(Vorbis CONFIG REQUIRED)
    target_link_libraries(arcade-lines PRIVATE
        SDL3::SDL3
        SDL3_ttf::SDL3_ttf
        libopenmpt::libopenmpt
        Vorbis::vorbisfile
    )
endif()

if(MSVC)
    target_compile_options(arcade-lines PRIVATE /W4)
else()
    target_compile_options(arcade-lines PRIVATE -Wall -Wextra -Wpedantic)
endif()

set(ARCADELINES_INSTALL_PACK "hd_2x" CACHE STRING "Asset pack bundled during install")

install(TARGETS arcade-lines RUNTIME DESTINATION bin)
install(DIRECTORY assets/fonts DESTINATION share/arcade-lines OPTIONAL)
if(ARCADELINES_INSTALL_PACK AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/assets/${ARCADELINES_INSTALL_PACK}")
    install(DIRECTORY "assets/${ARCADELINES_INSTALL_PACK}" DESTINATION share/arcade-lines/assets)
endif()
install(FILES LICENSE README.md DESTINATION share/arcade-lines OPTIONAL)

include(CTest)
if(BUILD_TESTING)
    add_test(NAME rules COMMAND arcade-lines --rules-test)
    add_test(NAME selftest COMMAND arcade-lines --selftest)
    set_tests_properties(rules selftest PROPERTIES
        ENVIRONMENT "SDL_VIDEODRIVER=dummy;SDL_AUDIODRIVER=dummy"
        TIMEOUT 180)
endif()
