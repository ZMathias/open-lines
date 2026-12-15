#!/usr/bin/env bash
# Set up a user-space Android build environment for the Arcade Lines port.
#
# Installs (all under $HOME, no root required):
#   - Android command-line tools, platform-tools (adb), platform, build-tools,
#     NDK and the SDK CMake       -> $ANDROID_HOME   (default ~/Android/Sdk)
#   - vcpkg (for arm64-android native deps: SDL3, SDL3_ttf, libopenmpt, vorbis)
#                                 -> $VCPKG_ROOT     (default ~/vcpkg)
#
# System packages are NOT installed here (they need root). On Arch Linux:
#   sudo pacman -S --needed base-devel cmake ninja git unzip zip curl pkgconf \
#       jdk17-openjdk android-tools sdl3 sdl3_ttf libopenmpt libvorbis libogg
#   sudo archlinux-java set java-17-openjdk
#
# Usage:
#   tools/setup-android-env.sh              # install everything that is missing
#   tools/setup-android-env.sh --check      # only report what is present/missing
#   tools/setup-android-env.sh --skip-vcpkg # Android SDK/NDK only
#   tools/setup-android-env.sh --skip-sdk   # vcpkg only
#
# Afterwards, in each new shell:
#   . tools/android-env.sh
#
# The script is idempotent: re-running it only fetches what is missing.
# Override versions/locations with environment variables (see below).

set -euo pipefail

# ---- Configuration (override via environment) -------------------------------
ANDROID_HOME="${ANDROID_HOME:-$HOME/Android/Sdk}"
VCPKG_ROOT="${VCPKG_ROOT:-$HOME/vcpkg}"

# Command-line tools build number (see developer.android.com/studio#command-tools).
CMDLINE_TOOLS_BUILD="${CMDLINE_TOOLS_BUILD:-11076708}"
CMDLINE_TOOLS_URL="${CMDLINE_TOOLS_URL:-https://dl.google.com/android/repository/commandlinetools-linux-${CMDLINE_TOOLS_BUILD}_latest.zip}"

ANDROID_PLATFORM="${ANDROID_PLATFORM:-android-35}"
ANDROID_BUILD_TOOLS="${ANDROID_BUILD_TOOLS:-35.0.0}"
ANDROID_NDK_VERSION="${ANDROID_NDK_VERSION:-27.2.12479018}"
ANDROID_CMAKE_VERSION="${ANDROID_CMAKE_VERSION:-3.22.1}"

# Rough free space needed on the SDK/vcpkg filesystem, in GiB.
MIN_FREE_GIB="${MIN_FREE_GIB:-6}"

# ---- Argument parsing --------------------------------------------------------
CHECK_ONLY=0
DO_SDK=1
DO_VCPKG=1
for arg in "$@"; do
    case "$arg" in
        --check) CHECK_ONLY=1 ;;
        --skip-vcpkg) DO_VCPKG=0 ;;
        --skip-sdk) DO_SDK=0 ;;
        -h|--help)
            sed -n '2,/^set -euo/p' "$0" | sed '$d' | sed 's/^# \{0,1\}//'
            exit 0
            ;;
        *)
            echo "Unknown option: $arg (try --help)" >&2
            exit 2
            ;;
    esac
done

# ---- Helpers -----------------------------------------------------------------
missing=0
info()  { printf '\033[1;34m[info]\033[0m  %s\n' "$*"; }
ok()    { printf '\033[1;32m[ ok ]\033[0m  %s\n' "$*"; }
warn()  { printf '\033[1;33m[warn]\033[0m  %s\n' "$*" >&2; }
fail()  { printf '\033[1;31m[fail]\033[0m  %s\n' "$*" >&2; missing=1; }
die()   { printf '\033[1;31m[fail]\033[0m  %s\n' "$*" >&2; exit 1; }

have() { command -v "$1" >/dev/null 2>&1; }

need_cmd() {
    local cmd="$1" hint="$2"
    if have "$cmd"; then ok "$cmd: $(command -v "$cmd")"; else fail "$cmd not found. $hint"; fi
}

# ---- 1. Host prerequisites ----------------------------------------------------
info "Checking host prerequisites"
need_cmd git   "Install with: sudo pacman -S git"
need_cmd cmake "Install with: sudo pacman -S cmake"
need_cmd ninja "Install with: sudo pacman -S ninja"
need_cmd curl  "Install with: sudo pacman -S curl"
need_cmd unzip "Install with: sudo pacman -S unzip"
need_cmd zip   "Install with: sudo pacman -S zip"
need_cmd python3 "Install with: sudo pacman -S python"
if ! have adb; then
    warn "adb not found (optional; only needed for USB installs): sudo pacman -S android-tools"
fi

# Java: Android Gradle Plugin 8.x wants JDK 17.
JAVA_BIN=""
for candidate in "${JAVA_HOME:-}/bin/java" /usr/lib/jvm/java-17-openjdk/bin/java "$(command -v java 2>/dev/null || true)"; do
    if [ -n "$candidate" ] && [ -x "$candidate" ]; then JAVA_BIN="$candidate"; break; fi
done
if [ -z "$JAVA_BIN" ]; then
    fail "java not found. Install with: sudo pacman -S jdk17-openjdk"
else
    java_ver="$("$JAVA_BIN" -version 2>&1 | sed -n '1s/.*"\([0-9]*\)[."].*/\1/p')"
    if [ "$java_ver" = "17" ]; then
        ok "java 17: $JAVA_BIN"
    else
        warn "java is version '${java_ver:-unknown}', JDK 17 is recommended (sudo archlinux-java set java-17-openjdk)"
    fi
fi

if [ "$missing" -ne 0 ]; then
    die "Install the missing host packages above, then re-run."
fi

# Disk space check (informational; warns, does not abort).
free_gib() { df -Pk "$1" 2>/dev/null | awk 'NR==2 {printf "%d", $4/1024/1024}'; }
probe_dir="$HOME"
mkdir -p "$(dirname "$ANDROID_HOME")" 2>/dev/null || true
[ -d "$(dirname "$ANDROID_HOME")" ] && probe_dir="$(dirname "$ANDROID_HOME")"
free="$(free_gib "$probe_dir")"
if [ -n "$free" ] && [ "$free" -lt "$MIN_FREE_GIB" ]; then
    warn "Only ${free} GiB free on $probe_dir; Android SDK+NDK, Gradle cache and vcpkg builds need roughly ${MIN_FREE_GIB}+ GiB."
else
    ok "Free space on $probe_dir: ${free:-?} GiB"
fi

SDKMANAGER="$ANDROID_HOME/cmdline-tools/latest/bin/sdkmanager"
NDK_DIR="$ANDROID_HOME/ndk/$ANDROID_NDK_VERSION"

# ---- 2. Android SDK / NDK -----------------------------------------------------
if [ "$DO_SDK" -eq 1 ]; then
    info "Android SDK at $ANDROID_HOME"

    if [ -x "$SDKMANAGER" ]; then
        ok "cmdline-tools present"
    elif [ "$CHECK_ONLY" -eq 1 ]; then
        fail "cmdline-tools missing ($SDKMANAGER)"
    else
        info "Downloading Android command-line tools (build $CMDLINE_TOOLS_BUILD)"
        tmp="$(mktemp -d)"
        trap 'rm -rf "$tmp"' EXIT
        curl -fL --retry 3 -o "$tmp/cmdline-tools.zip" "$CMDLINE_TOOLS_URL" \
            || die "Download failed. Check CMDLINE_TOOLS_BUILD/URL at developer.android.com/studio#command-tools"
        unzip -q "$tmp/cmdline-tools.zip" -d "$tmp"
        mkdir -p "$ANDROID_HOME/cmdline-tools"
        rm -rf "$ANDROID_HOME/cmdline-tools/latest"
        mv "$tmp/cmdline-tools" "$ANDROID_HOME/cmdline-tools/latest"
        ok "Installed cmdline-tools"
    fi

    if [ -x "$SDKMANAGER" ]; then
        export JAVA_HOME="${JAVA_HOME:-$(dirname "$(dirname "$(readlink -f "$JAVA_BIN")")")}"
        packages=(
            "platform-tools"
            "platforms;$ANDROID_PLATFORM"
            "build-tools;$ANDROID_BUILD_TOOLS"
            "ndk;$ANDROID_NDK_VERSION"
            "cmake;$ANDROID_CMAKE_VERSION"
        )
        installed="$("$SDKMANAGER" --sdk_root="$ANDROID_HOME" --list_installed 2>/dev/null || true)"
        to_install=()
        for p in "${packages[@]}"; do
            if grep -qF "$p" <<<"$installed"; then
                ok "SDK package: $p"
            else
                to_install+=("$p")
            fi
        done

        if [ "${#to_install[@]}" -gt 0 ]; then
            if [ "$CHECK_ONLY" -eq 1 ]; then
                for p in "${to_install[@]}"; do fail "SDK package missing: $p"; done
            else
                info "Accepting SDK licenses"
                yes | "$SDKMANAGER" --sdk_root="$ANDROID_HOME" --licenses >/dev/null 2>&1 || true
                info "Installing: ${to_install[*]}"
                "$SDKMANAGER" --sdk_root="$ANDROID_HOME" "${to_install[@]}"
                ok "Installed SDK packages"
            fi
        fi
    fi

    if [ -d "$NDK_DIR" ]; then
        ok "NDK: $NDK_DIR"
    elif [ "$CHECK_ONLY" -eq 0 ]; then
        fail "NDK not found at $NDK_DIR after install"
    fi
fi

# ---- 3. vcpkg ------------------------------------------------------------------
if [ "$DO_VCPKG" -eq 1 ]; then
    info "vcpkg at $VCPKG_ROOT"
    if [ -x "$VCPKG_ROOT/vcpkg" ]; then
        ok "vcpkg present: $("$VCPKG_ROOT/vcpkg" version 2>/dev/null | head -n1)"
    elif [ "$CHECK_ONLY" -eq 1 ]; then
        fail "vcpkg missing ($VCPKG_ROOT)"
    else
        if [ ! -d "$VCPKG_ROOT/.git" ]; then
            info "Cloning vcpkg"
            git clone --depth 1 https://github.com/microsoft/vcpkg.git "$VCPKG_ROOT"
        fi
        info "Bootstrapping vcpkg"
        "$VCPKG_ROOT/bootstrap-vcpkg.sh" -disableMetrics
        ok "vcpkg ready"
    fi
fi

# ---- 4. Summary ------------------------------------------------------------------
echo
if [ "$missing" -ne 0 ]; then
    die "Some components are missing (see above)."
fi

if [ "$CHECK_ONLY" -eq 1 ]; then
    ok "Environment check passed."
else
    ok "Android environment is ready."
fi
cat <<EOF

Next steps:
  . tools/android-env.sh        # exports ANDROID_HOME, ANDROID_NDK_HOME, VCPKG_ROOT, JAVA_HOME, PATH

Resolved locations:
  ANDROID_HOME     = $ANDROID_HOME
  ANDROID_NDK_HOME = $NDK_DIR
  VCPKG_ROOT       = $VCPKG_ROOT
EOF
