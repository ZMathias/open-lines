cmake_minimum_required(VERSION 3.20)
project(arcade_lines_port VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(ARCADELINES_WIN32_CONSOLE "Keep a console window attached on Windows" OFF)
set(ARCADELINES_INSTALL_PACK "hd_2x" CACHE STRING "Asset pack bundled during install")

set(ARCADELINES_SOURCES
    src/main.cpp
    src/app.cpp
    src/assets.cpp
    src/audio.cpp
    src/backdrop.cpp
    src/blowfish.cpp
    src/board_renderer.cpp
    src/dialogs.cpp
    src/game.cpp
    src/game_view.cpp
    src/hints.cpp
    src/level.cpp
    src/menu_ui.cpp
    src/persistence.cpp
    src/platform.cpp
    src/procedural_assets.cpp
    src/touch_menu.cpp
    src/ui_draw.cpp
    src/view_metrics.cpp
)

if(ANDROID)
    add_library(main SHARED ${ARCADELINES_SOURCES} src/android_assets.cpp)
    set(ARCADELINES_TARGET main)

    set(SDL_SHARED ON CACHE BOOL "" FORCE)
    set(SDL_STATIC OFF CACHE BOOL "" FORCE)
    set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
    set(SDL_EXAMPLES OFF CACHE BOOL "" FORCE)
    set(SDL_ANDROID_JAR OFF CACHE BOOL "" FORCE)
    add_subdirectory(third_party/SDL EXCLUDE_FROM_ALL)

    set(_arcadelines_prev_shared "${BUILD_SHARED_LIBS}")
    set(BUILD_SHARED_LIBS OFF)
    set(SDLTTF_VENDORED OFF CACHE BOOL "" FORCE)
    set(SDLTTF_PLUTOSVG OFF CACHE BOOL "" FORCE)
    set(SDLTTF_HARFBUZZ ON CACHE BOOL "" FORCE)
    set(SDLTTF_SAMPLES OFF CACHE BOOL "" FORCE)
    add_subdirectory(third_party/SDL_ttf EXCLUDE_FROM_ALL)
    set(BUILD_SHARED_LIBS "${_arcadelines_prev_shared}")

    set(_prefer_cmake_config ON)
else()
    add_executable(arcade-lines ${ARCADELINES_SOURCES})
    set(ARCADELINES_TARGET arcade-lines)

    if((WIN32 AND NOT MINGW) OR CMAKE_TOOLCHAIN_FILE MATCHES "vcpkg" OR DEFINED VCPKG_TARGET_TRIPLET)
        set(_prefer_cmake_config ON)
    else()
        set(_prefer_cmake_config OFF)
    endif()
endif()

target_include_directories(${ARCADELINES_TARGET} PRIVATE src)

if(NOT ANDROID)
if(_prefer_cmake_config)
    find_package(SDL3 CONFIG QUIET)
    find_package(SDL3_ttf CONFIG QUIET)
    find_package(libopenmpt CONFIG QUIET)
    find_package(Vorbis CONFIG QUIET)
    if(NOT (SDL3_FOUND AND SDL3_ttf_FOUND AND libopenmpt_FOUND AND Vorbis_FOUND))
        find_package(PkgConfig QUIET)
    endif()
else()
    find_package(PkgConfig QUIET)
endif()

if(NOT SDL3_FOUND AND PkgConfig_FOUND)
    pkg_check_modules(SDL3 QUIET IMPORTED_TARGET sdl3)
endif()
if(NOT SDL3_ttf_FOUND AND PkgConfig_FOUND)
    pkg_check_modules(SDL3TTF QUIET IMPORTED_TARGET sdl3-ttf)
endif()
if(NOT libopenmpt_FOUND AND PkgConfig_FOUND)
    pkg_check_modules(OPENMPT QUIET IMPORTED_TARGET libopenmpt)
endif()
if(NOT Vorbis_FOUND AND PkgConfig_FOUND)
    pkg_check_modules(VORBIS QUIET IMPORTED_TARGET vorbisfile vorbis ogg)
endif()
endif()

if(TARGET SDL3::SDL3)
    target_link_libraries(${ARCADELINES_TARGET} PRIVATE SDL3::SDL3)
elseif(TARGET PkgConfig::SDL3)
    target_link_libraries(${ARCADELINES_TARGET} PRIVATE PkgConfig::SDL3)
else()
    find_package(SDL3 CONFIG REQUIRED)
    target_link_libraries(${ARCADELINES_TARGET} PRIVATE SDL3::SDL3)
endif()

if(TARGET SDL3_ttf::SDL3_ttf)
    target_link_libraries(${ARCADELINES_TARGET} PRIVATE SDL3_ttf::SDL3_ttf)
elseif(TARGET PkgConfig::SDL3TTF)
    target_link_libraries(${ARCADELINES_TARGET} PRIVATE PkgConfig::SDL3TTF)
else()
    find_package(SDL3_ttf CONFIG REQUIRED)
    target_link_libraries(${ARCADELINES_TARGET} PRIVATE SDL3_ttf::SDL3_ttf)
endif()

if(TARGET libopenmpt::libopenmpt)
    target_link_libraries(${ARCADELINES_TARGET} PRIVATE libopenmpt::libopenmpt)
elseif(TARGET PkgConfig::OPENMPT)
    target_link_libraries(${ARCADELINES_TARGET} PRIVATE PkgConfig::OPENMPT)
else()
    find_package(libopenmpt CONFIG REQUIRED)
    target_link_libraries(${ARCADELINES_TARGET} PRIVATE libopenmpt::libopenmpt)
endif()

if(TARGET Vorbis::vorbisfile)
    target_link_libraries(${ARCADELINES_TARGET} PRIVATE Vorbis::vorbisfile)
elseif(TARGET PkgConfig::VORBIS)
    target_link_libraries(${ARCADELINES_TARGET} PRIVATE PkgConfig::VORBIS)
else()
    find_package(Vorbis CONFIG REQUIRED)
    target_link_libraries(${ARCADELINES_TARGET} PRIVATE Vorbis::vorbisfile)
endif()

if(ANDROID)
    target_link_libraries(${ARCADELINES_TARGET} PRIVATE log)
endif()

if(MSVC)
    target_compile_options(${ARCADELINES_TARGET} PRIVATE /W4 /utf-8)
else()
    target_compile_options(${ARCADELINES_TARGET} PRIVATE -Wall -Wextra -Wpedantic)
endif()

if(WIN32)
    target_compile_definitions(arcade-lines PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
    set_target_properties(arcade-lines PROPERTIES
        WIN32_EXECUTABLE $<NOT:$<BOOL:${ARCADELINES_WIN32_CONSOLE}>>
    )
endif()

if(NOT ANDROID)
if(WIN32)
    set(ARCADELINES_INSTALL_BINDIR ".")
    set(ARCADELINES_INSTALL_FONTDIR "assets")
    set(ARCADELINES_INSTALL_ASSETDIR "assets")
else()
    set(ARCADELINES_INSTALL_BINDIR "bin")
    set(ARCADELINES_INSTALL_FONTDIR "share/arcade-lines")
    set(ARCADELINES_INSTALL_ASSETDIR "share/arcade-lines/assets")
endif()

install(TARGETS arcade-lines RUNTIME DESTINATION "${ARCADELINES_INSTALL_BINDIR}")
install(DIRECTORY assets/fonts DESTINATION "${ARCADELINES_INSTALL_FONTDIR}" OPTIONAL)
if(ARCADELINES_INSTALL_PACK AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/assets/${ARCADELINES_INSTALL_PACK}")
    install(DIRECTORY "assets/${ARCADELINES_INSTALL_PACK}" DESTINATION "${ARCADELINES_INSTALL_ASSETDIR}")
endif()

if(WIN32 AND CMAKE_VERSION VERSION_GREATER_EQUAL "3.21")
    if(NOT DEFINED VCPKG_TARGET_TRIPLET)
        add_custom_command(TARGET arcade-lines POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E
                "$<IF:$<BOOL:$<TARGET_RUNTIME_DLLS:arcade-lines>>,copy_if_different,true>"
                "$<$<BOOL:$<TARGET_RUNTIME_DLLS:arcade-lines>>:$<TARGET_RUNTIME_DLLS:arcade-lines>;$<TARGET_FILE_DIR:arcade-lines>>"
            COMMAND_EXPAND_LISTS
        )
    endif()

    set(_arcadelines_dep_dirs "")
    foreach(_prefix IN LISTS CMAKE_PREFIX_PATH CMAKE_FIND_ROOT_PATH)
        file(TO_CMAKE_PATH "${_prefix}" _prefix_norm)
        if(EXISTS "${_prefix_norm}/bin")
            list(APPEND _arcadelines_dep_dirs "${_prefix_norm}/bin")
        endif()
        if(EXISTS "${_prefix_norm}/sys-root/mingw/bin")
            list(APPEND _arcadelines_dep_dirs "${_prefix_norm}/sys-root/mingw/bin")
        endif()
    endforeach()
    if(MINGW AND CMAKE_CXX_COMPILER)
        get_filename_component(_cxx_bin_dir "${CMAKE_CXX_COMPILER}" DIRECTORY)
        list(APPEND _arcadelines_dep_dirs "${_cxx_bin_dir}")
        foreach(_mingw_dll libstdc++-6.dll libgcc_s_seh-1.dll libgcc_s_dw2-1.dll libwinpthread-1.dll)
            execute_process(
                COMMAND "${CMAKE_CXX_COMPILER}" "-print-file-name=${_mingw_dll}"
                OUTPUT_VARIABLE _mingw_dll_path
                OUTPUT_STRIP_TRAILING_WHITESPACE
                ERROR_QUIET
            )
            if(_mingw_dll_path AND EXISTS "${_mingw_dll_path}")
                get_filename_component(_mingw_dll_dir "${_mingw_dll_path}" DIRECTORY)
                list(APPEND _arcadelines_dep_dirs "${_mingw_dll_dir}")
            endif()
        endforeach()
    endif()
    list(REMOVE_DUPLICATES _arcadelines_dep_dirs)

    set(_vcpkg_bin_genex "")
    if(DEFINED VCPKG_INSTALLED_DIR AND DEFINED VCPKG_TARGET_TRIPLET)
        file(TO_CMAKE_PATH "${VCPKG_INSTALLED_DIR}" _vcpkg_inst_dir)
        set(_vcpkg_bin_genex "$<IF:$<CONFIG:Debug>,${_vcpkg_inst_dir}/${VCPKG_TARGET_TRIPLET}/debug/bin,${_vcpkg_inst_dir}/${VCPKG_TARGET_TRIPLET}/bin>")
    endif()

    set(_arcadelines_objdump "")
    if(CMAKE_OBJDUMP)
        file(TO_CMAKE_PATH "${CMAKE_OBJDUMP}" _arcadelines_objdump)
    endif()

    install(CODE "
        set(_arcadelines_exe \"$<TARGET_FILE:arcade-lines>\")
        set(_arcadelines_dep_dirs \"${_arcadelines_dep_dirs};${_vcpkg_bin_genex}\")
        set(_arcadelines_bindir \"${ARCADELINES_INSTALL_BINDIR}\")
        set(_arcadelines_objdump \"${_arcadelines_objdump}\")
    ")
    install(CODE [[
        if(EXISTS "${_arcadelines_exe}")
            set(CMAKE_GET_RUNTIME_DEPENDENCIES_PLATFORM "windows+pe")
            if(_arcadelines_objdump)
                set(CMAKE_OBJDUMP "${_arcadelines_objdump}")
            endif()
            list(FILTER _arcadelines_dep_dirs EXCLUDE REGEX "^$")
            list(REMOVE_DUPLICATES _arcadelines_dep_dirs)
            file(GET_RUNTIME_DEPENDENCIES
                EXECUTABLES "${_arcadelines_exe}"
                RESOLVED_DEPENDENCIES_VAR _resolved_deps
                UNRESOLVED_DEPENDENCIES_VAR _unresolved_deps
                DIRECTORIES ${_arcadelines_dep_dirs}
                PRE_EXCLUDE_REGEXES
                    "^api-ms-"
                    "^ext-ms-"
                    "^advapi32\\.dll$"
                    "^avrt\\.dll$"
                    "^bcrypt\\.dll$"
                    "^cfgmgr32\\.dll$"
                    "^combase\\.dll$"
                    "^comctl32\\.dll$"
                    "^comdlg32\\.dll$"
                    "^crypt32\\.dll$"
                    "^d3d11\\.dll$"
                    "^d3d9\\.dll$"
                    "^dbghelp\\.dll$"
                    "^dwmapi\\.dll$"
                    "^dxgi\\.dll$"
                    "^gdi32\\.dll$"
                    "^hid\\.dll$"
                    "^imm32\\.dll$"
                    "^iphlpapi\\.dll$"
                    "^kernel32\\.dll$"
                    "^msvcrt\\.dll$"
                    "^netapi32\\.dll$"
                    "^ntdll\\.dll$"
                    "^ole32\\.dll$"
                    "^oleaut32\\.dll$"
                    "^opengl32\\.dll$"
                    "^powrprof\\.dll$"
                    "^psapi\\.dll$"
                    "^rpcrt4\\.dll$"
                    "^secur32\\.dll$"
                    "^setupapi\\.dll$"
                    "^shcore\\.dll$"
                    "^shell32\\.dll$"
                    "^shlwapi\\.dll$"
                    "^ucrtbase\\.dll$"
                    "^user32\\.dll$"
                    "^userenv\\.dll$"
                    "^usp10\\.dll$"
                    "^uxtheme\\.dll$"
                    "^version\\.dll$"
                    "^winmm\\.dll$"
                    "^winspool\\.drv$"
                    "^wintrust\\.dll$"
                    "^ws2_32\\.dll$"
                    "^xinput.*\\.dll$"
                    "^azureattest.*"
                    "^hvsifiletrust.*"
                    "^pdmutilities.*"
                POST_EXCLUDE_REGEXES
                    ".*[Ss][Yy][Ss][Tt][Ee][Mm]32/.*"
                    ".*[Ss][Yy][Ss][Ww][Oo][Ww]64/.*"
                    ".*[Ww][Ii][Nn][Dd][Oo][Ww][Ss]/[Ww]in[Ss]x[Ss]/.*"
            )
            if(_arcadelines_bindir STREQUAL ".")
                set(_arcadelines_dest "${CMAKE_INSTALL_PREFIX}")
            else()
                set(_arcadelines_dest "${CMAKE_INSTALL_PREFIX}/${_arcadelines_bindir}")
            endif()
            foreach(_dep IN LISTS _resolved_deps)
                file(INSTALL
                    DESTINATION "${_arcadelines_dest}"
                    TYPE SHARED_LIBRARY
                    FOLLOW_SYMLINK_CHAIN
                    FILES "${_dep}"
                )
            endforeach()
            if(_unresolved_deps)
                message(STATUS "Skipping unresolved Windows runtime DLLs (assumed system DLLs): ${_unresolved_deps}")
            endif()
        endif()
    ]])
endif()

if(MSVC)
    set(CMAKE_INSTALL_SYSTEM_RUNTIME_DESTINATION "${ARCADELINES_INSTALL_BINDIR}")
    set(CMAKE_INSTALL_SYSTEM_RUNTIME_LIBS_NO_WARNINGS TRUE)
    include(InstallRequiredSystemLibraries)
endif()

if(ARCADELINES_INSTALL_PACK STREQUAL "hd_2x")
    set(_arcadelines_pkg_name "arcade-lines-2x")
elseif(ARCADELINES_INSTALL_PACK STREQUAL "hd_4x")
    set(_arcadelines_pkg_name "arcade-lines-4x")
else()
    set(_arcadelines_pkg_name "arcade-lines")
endif()

if(WIN32)
    set(_arcadelines_pkg_os "windows")
    set(CPACK_GENERATOR "ZIP")
elseif(APPLE)
    set(_arcadelines_pkg_os "macos")
    set(CPACK_GENERATOR "TGZ")
else()
    set(_arcadelines_pkg_os "linux")
    set(CPACK_GENERATOR "TGZ")
endif()

if(CMAKE_SYSTEM_PROCESSOR MATCHES "^(AMD64|amd64|x86_64)$")
    set(_arcadelines_pkg_arch "x86_64")
elseif(CMAKE_SYSTEM_PROCESSOR MATCHES "^(ARM64|arm64|aarch64)$")
    set(_arcadelines_pkg_arch "arm64")
elseif(CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86|i686|i386)$")
    set(_arcadelines_pkg_arch "x86")
else()
    set(_arcadelines_pkg_arch "${CMAKE_SYSTEM_PROCESSOR}")
endif()

set(CPACK_PACKAGE_NAME "${_arcadelines_pkg_name}")
set(CPACK_PACKAGE_VERSION "${PROJECT_VERSION}")
set(CPACK_PACKAGE_FILE_NAME "${_arcadelines_pkg_name}-${_arcadelines_pkg_os}-${_arcadelines_pkg_arch}")
set(CPACK_INCLUDE_TOPLEVEL_DIRECTORY ON)
include(CPack)

include(CTest)
if(BUILD_TESTING)
    add_test(NAME rules COMMAND arcade-lines --rules-test)
    add_test(NAME selftest COMMAND arcade-lines --selftest)
    add_test(NAME layout COMMAND arcade-lines --layout-test)
    set_tests_properties(rules selftest layout PROPERTIES
        ENVIRONMENT "SDL_VIDEODRIVER=dummy;SDL_AUDIODRIVER=dummy"
        TIMEOUT 180)
endif()
endif()
