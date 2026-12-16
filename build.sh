#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"

PLATFORM=""
CONFIG=""
PACKS=""
CLEAN=0
RUN_TESTS=0
GRADLE_OFFLINE=0

usage() {
    cat <<'EOF'
Usage: ./build.sh -p <windows|linux|android> [options]

Options:
  -p, --platform <target>   Target platform: windows, linux, or android (required)
  -c, --config <type>       Build config: Release or Debug
                            (defaults: Release for linux/windows, Debug for android)
      --packs <list>        Android asset packs to bundle (e.g. hd_2x or hd_2x,hd_4x)
      --offline             Pass --offline to Gradle (android)
      --clean               Clean target build directory before building
  -t, --test                Run CTest suite after building (linux)
  -h, --help                Show this help
EOF
}

while [[ $# -gt 0 ]]; do
    case "$1" in
        -p|--platform)
            [[ $# -ge 2 ]] || { echo "error: $1 requires an argument" >&2; exit 2; }
            PLATFORM="$2"
            shift 2
            ;;
        --platform=*)
            PLATFORM="${1#*=}"
            shift
            ;;
        -c|--config)
            [[ $# -ge 2 ]] || { echo "error: $1 requires an argument" >&2; exit 2; }
            CONFIG="$2"
            shift 2
            ;;
        --config=*)
            CONFIG="${1#*=}"
            shift
            ;;
        --packs)
            [[ $# -ge 2 ]] || { echo "error: $1 requires an argument" >&2; exit 2; }
            PACKS="$2"
            shift 2
            ;;
        --packs=*)
            PACKS="${1#*=}"
            shift
            ;;
        --offline)
            GRADLE_OFFLINE=1
            shift
            ;;
        --clean)
            CLEAN=1
            shift
            ;;
        -t|--test)
            RUN_TESTS=1
            shift
            ;;
        -h|--help)
            usage
            exit 0
            ;;
        *)
            echo "error: unknown option: $1" >&2
            usage >&2
            exit 2
            ;;
    esac
done

if [[ -z "$PLATFORM" ]]; then
    echo "error: --platform (-p) is required: windows, linux, or android" >&2
    usage >&2
    exit 2
fi

PLATFORM_LOWER="$(printf '%s' "$PLATFORM" | tr '[:upper:]' '[:lower:]')"
case "$PLATFORM_LOWER" in
    linux|windows|android) ;;
    *)
        echo "error: invalid platform '$PLATFORM' (expected windows, linux, or android)" >&2
        exit 2
        ;;
esac

if [[ -n "$CONFIG" ]]; then
    case "$(printf '%s' "$CONFIG" | tr '[:upper:]' '[:lower:]')" in
        debug) CONFIG="Debug" ;;
        release) CONFIG="Release" ;;
        *)
            echo "error: invalid config '$CONFIG' (expected Debug or Release)" >&2
            exit 2
            ;;
    esac
else
    if [[ "$PLATFORM_LOWER" == "android" ]]; then
        CONFIG="Debug"
    else
        CONFIG="Release"
    fi
fi

jobs() {
    if command -v nproc >/dev/null 2>&1; then
        nproc
    else
        echo 4
    fi
}

cmake_generator_args() {
    if command -v ninja >/dev/null 2>&1; then
        printf '%s\n' "-G" "Ninja"
    fi
}

build_linux() {
    local build_dir="$ROOT_DIR/build"
    if [[ "$CONFIG" == "Debug" ]]; then
        build_dir="$ROOT_DIR/build-debug"
    fi

    if [[ "$CLEAN" -eq 1 ]]; then
        rm -rf "$build_dir"
    fi

    local -a gen_args=()
    mapfile -t gen_args < <(cmake_generator_args)

    cmake -S "$ROOT_DIR" -B "$build_dir" "${gen_args[@]}" -DCMAKE_BUILD_TYPE="$CONFIG"
    cmake --build "$build_dir" -j "$(jobs)"

    if [[ "$RUN_TESTS" -eq 1 ]]; then
        ctest --test-dir "$build_dir" --output-on-failure
    fi

    echo "Linux ($CONFIG) built: $build_dir/arcade-lines"
}

build_windows() {
    local build_dir="$ROOT_DIR/build-windows"
    if [[ "$CONFIG" == "Debug" ]]; then
        build_dir="$ROOT_DIR/build-windows-debug"
    fi

    if [[ "$CLEAN" -eq 1 ]]; then
        rm -rf "$build_dir"
    fi

    local -a gen_args=()
    mapfile -t gen_args < <(cmake_generator_args)

    local mingw_prefix="${MINGW_PREFIX:-x86_64-w64-mingw32}"
    local is_windows_host=0
    case "$(uname -s)" in
        MINGW*|MSYS*|CYGWIN*|Windows_NT) is_windows_host=1 ;;
    esac

    if command -v "${mingw_prefix}-g++" >/dev/null 2>&1; then
        cmake -S "$ROOT_DIR" -B "$build_dir" "${gen_args[@]}" \
            -DCMAKE_TOOLCHAIN_FILE="$ROOT_DIR/cmake/toolchains/mingw-w64.cmake" \
            -DCMAKE_BUILD_TYPE="$CONFIG"
        cmake --build "$build_dir" -j "$(jobs)"
    elif [[ "$is_windows_host" -eq 1 ]]; then
        local vcpkg_root="${VCPKG_ROOT:-$HOME/vcpkg}"
        if [[ -f "$vcpkg_root/scripts/buildsystems/vcpkg.cmake" ]]; then
            cmake -S "$ROOT_DIR" -B "$build_dir" "${gen_args[@]}" \
                -DCMAKE_TOOLCHAIN_FILE="$vcpkg_root/scripts/buildsystems/vcpkg.cmake" \
                -DVCPKG_TARGET_TRIPLET="${VCPKG_TARGET_TRIPLET:-x64-windows}" \
                -DCMAKE_BUILD_TYPE="$CONFIG"
            cmake --build "$build_dir" --config "$CONFIG" -j "$(jobs)"
        else
            cmake -S "$ROOT_DIR" -B "$build_dir" "${gen_args[@]}" \
                -DCMAKE_BUILD_TYPE="$CONFIG"
            cmake --build "$build_dir" --config "$CONFIG" -j "$(jobs)"
        fi
    else
        echo "error: Windows toolchain not found (${mingw_prefix}-g++ not in PATH)." >&2
        echo "Install MinGW-w64 cross-compiler and target dependencies (SDL3, SDL3_ttf, libopenmpt, libvorbis)," >&2
        echo "or run on Windows with Visual Studio / vcpkg." >&2
        exit 1
    fi

    echo "Windows ($CONFIG) built in: $build_dir"
}

build_android() {
    if [[ -f "$ROOT_DIR/tools/android-env.sh" ]]; then
        # shellcheck source=tools/android-env.sh
        . "$ROOT_DIR/tools/android-env.sh"
    fi

    if [[ ! -x "$ROOT_DIR/android/gradlew" ]]; then
        echo "error: missing executable $ROOT_DIR/android/gradlew" >&2
        exit 1
    fi

    local task="assembleDebug"
    local apk_rel="android/app/build/outputs/apk/debug/app-debug.apk"
    if [[ "$CONFIG" == "Release" ]]; then
        task="assembleRelease"
        apk_rel="android/app/build/outputs/apk/release/app-release-unsigned.apk"
    fi

    local -a gradle_args=("--no-daemon")
    if [[ "$GRADLE_OFFLINE" -eq 1 ]]; then
        gradle_args+=("--offline")
    fi
    if [[ "$CLEAN" -eq 1 ]]; then
        gradle_args=("clean" "${gradle_args[@]}")
    fi
    if [[ -n "$PACKS" ]]; then
        gradle_args+=("-PARCADELINES_PACKS=$PACKS")
    fi

    (
        cd "$ROOT_DIR/android"
        ./gradlew "$task" "${gradle_args[@]}"
    )

    echo "Android ($CONFIG) built: $ROOT_DIR/$apk_rel"
}

case "$PLATFORM_LOWER" in
    linux) build_linux ;;
    windows) build_windows ;;
    android) build_android ;;
esac
