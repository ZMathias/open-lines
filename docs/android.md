# Android Port

Builds an `arm64-v8a` sideloadable APK using Gradle, the Android NDK, SDL3 (`SDLActivity`), `SDL3_ttf`, `libopenmpt`, and `libvorbis`.

## One-time environment setup (Arch Linux)

1. Install host packages:

   ```bash
   sudo pacman -S --needed base-devel cmake ninja git unzip zip curl pkgconf \
       jdk17-openjdk android-tools sdl3 sdl3_ttf libopenmpt libvorbis libogg
   sudo archlinux-java set java-17-openjdk
   ```

2. Install the Android SDK, NDK, and vcpkg into `$HOME`:

   ```bash
   tools/setup-android-env.sh
   ```

3. Ensure the `third_party/SDL` and `third_party/SDL_ttf` submodules are checked out:

   ```bash
   git submodule update --init --depth 1
   ```

## Building the APK

```bash
. tools/android-env.sh
cd android
./gradlew assembleDebug
```

Output: `android/app/build/outputs/apk/debug/app-debug.apk`.

By default Gradle invokes `tools/android_stage_assets.py` to bundle `assets/fonts` and `assets/hd_2x`. To include `hd_4x` as well (larger APK; auto-disabled at runtime on GPUs whose max texture size is below 5092 px):

```bash
./gradlew assembleDebug -PARCADELINES_PACKS=hd_2x,hd_4x
```

## Installing on a phone or tablet

Enable **Developer options → USB debugging**, connect the device, and run:

```bash
adb install -r android/app/build/outputs/apk/debug/app-debug.apk
```

Or copy `app-debug.apk` directly to the device and open it from a file manager. On first launch (or after an upgrade), bundled assets are extracted once into private internal storage with a progress bar.

## Simulating mobile layouts on desktop

Use `--form-factor` and `--insets` with `--window` and `--scale`:

```bash
./build/arcade-lines --data assets/hd_2x --form-factor phone \
    --window 1080x2400 --scale 2.625 --insets 0,96,0,63
```

Run the geometry assertions and screenshot matrix headless:

```bash
SDL_VIDEODRIVER=offscreen ./build/arcade-lines --layout-test
./tools/layout_matrix.sh
```
