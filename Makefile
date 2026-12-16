BUILD_DIR ?= build
BUILD_TYPE ?= Release
DIST_DIR ?= dist
PACKAGE_NAME ?= arcade-lines-2x
PACKAGE_PACK ?= hd_2x
HOST_OS := $(shell uname -s 2>/dev/null || echo Unknown)
PACKAGE_ARCH := $(shell uname -m 2>/dev/null || echo x86_64)
IS_WINDOWS_HOST := $(strip $(filter MINGW% MSYS% CYGWIN% Windows_NT,$(HOST_OS) $(OS)))

ifeq ($(IS_WINDOWS_HOST),)
WIN_BUILD_DIR ?= build-windows
else
WIN_BUILD_DIR ?= $(BUILD_DIR)
endif

MINGW_PREFIX ?= x86_64-w64-mingw32
WIN_TOOLCHAIN ?= cmake/toolchains/mingw-w64.cmake

ifeq ($(WIN_ARCH),)
ifneq ($(filter i686-%,$(MINGW_PREFIX)),)
WIN_ARCH := x86
else ifneq ($(filter aarch64-%,$(MINGW_PREFIX)),)
WIN_ARCH := arm64
else ifneq ($(IS_WINDOWS_HOST),)
ifeq ($(PROCESSOR_ARCHITECTURE),ARM64)
WIN_ARCH := arm64
else ifeq ($(PROCESSOR_ARCHITECTURE),x86)
WIN_ARCH := x86
else
WIN_ARCH := x86_64
endif
else
WIN_ARCH := x86_64
endif
endif

PACKAGE_STAGE := $(DIST_DIR)/$(PACKAGE_NAME)
PACKAGE_ARCHIVE := $(DIST_DIR)/$(PACKAGE_NAME)-linux-$(PACKAGE_ARCH).tar.gz
WIN_PACKAGE_STAGE := $(DIST_DIR)/$(PACKAGE_NAME)-windows-$(WIN_ARCH)
WIN_PACKAGE_ARCHIVE := $(DIST_DIR)/$(PACKAGE_NAME)-windows-$(WIN_ARCH).zip

ENV_SETUP := if [ -f tools/build-env.sh ]; then . ./tools/build-env.sh; fi
WIN_ENV_SETUP := if [ -d "$${ARC:-/home/archvm/opt/arcade/root}/usr/bin" ]; then export PATH="$${ARC:-/home/archvm/opt/arcade/root}/usr/bin:$$PATH"; fi

.PHONY: all configure build test run hd-assets package \
	configure-windows windows build-windows test-windows package-windows package-all clean

all: build

configure:
ifeq ($(IS_WINDOWS_HOST),)
	@bash -c '$(ENV_SETUP); GEN=""; if command -v ninja >/dev/null 2>&1; then GEN="-G Ninja"; fi; cmake -S . -B "$(BUILD_DIR)" $$GEN -DCMAKE_BUILD_TYPE="$(BUILD_TYPE)" -DARCADELINES_INSTALL_PACK="$(PACKAGE_PACK)" $(CMAKE_ARGS)'
else
	@$(MAKE) configure-windows WIN_BUILD_DIR="$(BUILD_DIR)"
endif

build:
	@if [ ! -f "$(BUILD_DIR)/CMakeCache.txt" ]; then $(MAKE) configure; fi
ifeq ($(IS_WINDOWS_HOST),)
	@bash -c '$(ENV_SETUP); JOBS=$$(nproc 2>/dev/null || echo 4); cmake --build "$(BUILD_DIR)" --config "$(BUILD_TYPE)" -j "$$JOBS"'
else
	@bash -c 'JOBS=$$(nproc 2>/dev/null || echo 4); cmake --build "$(BUILD_DIR)" --config "$(BUILD_TYPE)" -j "$$JOBS"'
endif

test: build
ifeq ($(IS_WINDOWS_HOST),)
	@bash -c '$(ENV_SETUP); ctest --test-dir "$(BUILD_DIR)" -C "$(BUILD_TYPE)" --output-on-failure'
else
	@bash -c 'ctest --test-dir "$(BUILD_DIR)" -C "$(BUILD_TYPE)" --output-on-failure'
endif

run: build
ifeq ($(IS_WINDOWS_HOST),)
	@bash -c '$(ENV_SETUP); exec "./$(BUILD_DIR)/arcade-lines"'
else
	@bash -c 'if [ -x "./$(BUILD_DIR)/arcade-lines.exe" ]; then exec "./$(BUILD_DIR)/arcade-lines.exe"; else exec "./$(BUILD_DIR)/$(BUILD_TYPE)/arcade-lines.exe"; fi'
endif

hd-assets:
	python3 tools/build_hd_assets.py
	python3 tools/build_magnet_hint.py

package:
ifeq ($(IS_WINDOWS_HOST),)
	@$(MAKE) build
	@rm -rf "$(PACKAGE_STAGE)" "$(PACKAGE_ARCHIVE)"
	@mkdir -p "$(PACKAGE_STAGE)/assets"
	@cp "$(BUILD_DIR)/arcade-lines" "$(PACKAGE_STAGE)/arcade-lines"
	@if command -v strip >/dev/null 2>&1; then strip "$(PACKAGE_STAGE)/arcade-lines"; fi
	@cp -a "assets/$(PACKAGE_PACK)" "$(PACKAGE_STAGE)/assets/$(PACKAGE_PACK)"
	@cp -a assets/fonts "$(PACKAGE_STAGE)/assets/fonts"
	@tar -C "$(DIST_DIR)" -czf "$(PACKAGE_ARCHIVE)" "$(PACKAGE_NAME)"
	@echo "Packaged: $(PACKAGE_ARCHIVE)"
else
	@$(MAKE) package-windows WIN_BUILD_DIR="$(BUILD_DIR)"
endif

configure-windows:
ifeq ($(IS_WINDOWS_HOST),)
	@bash -c '$(WIN_ENV_SETUP); \
		if ! command -v "$(MINGW_PREFIX)-g++" >/dev/null 2>&1 && [ -z "$(WIN_CMAKE_ARGS)" ]; then \
			echo "Missing $(MINGW_PREFIX)-g++ (install mingw-w64 or pass WIN_CMAKE_ARGS=...)"; \
			exit 1; \
		fi; \
		GEN=""; if command -v ninja >/dev/null 2>&1; then GEN="-G Ninja"; fi; \
		TC=""; if [ -f "$(WIN_TOOLCHAIN)" ]; then TC="-DCMAKE_TOOLCHAIN_FILE=$(WIN_TOOLCHAIN)"; fi; \
		cmake -S . -B "$(WIN_BUILD_DIR)" $$GEN $$TC -DMINGW_PREFIX="$(MINGW_PREFIX)" -DCMAKE_BUILD_TYPE="$(BUILD_TYPE)" -DARCADELINES_INSTALL_PACK="$(PACKAGE_PACK)" $(WIN_CMAKE_ARGS)'
else
	@bash -c 'GEN=""; \
		if command -v ninja >/dev/null 2>&1 && (command -v cl >/dev/null 2>&1 || command -v g++ >/dev/null 2>&1 || command -v clang++ >/dev/null 2>&1); then \
			GEN="-G Ninja"; \
		fi; \
		TC=""; if [ -n "$${VCPKG_ROOT:-}" ] && [ -f "$${VCPKG_ROOT}/scripts/buildsystems/vcpkg.cmake" ]; then TC="-DCMAKE_TOOLCHAIN_FILE=$${VCPKG_ROOT}/scripts/buildsystems/vcpkg.cmake"; fi; \
		cmake -S . -B "$(WIN_BUILD_DIR)" $$GEN $$TC -DCMAKE_BUILD_TYPE="$(BUILD_TYPE)" -DARCADELINES_INSTALL_PACK="$(PACKAGE_PACK)" $(CMAKE_ARGS) $(WIN_CMAKE_ARGS)'
endif

windows: build-windows

build-windows:
	@if [ ! -f "$(WIN_BUILD_DIR)/CMakeCache.txt" ]; then $(MAKE) configure-windows; fi
ifeq ($(IS_WINDOWS_HOST),)
	@bash -c '$(WIN_ENV_SETUP); JOBS=$$(nproc 2>/dev/null || echo 4); cmake --build "$(WIN_BUILD_DIR)" --config "$(BUILD_TYPE)" -j "$$JOBS"'
else
	@bash -c 'JOBS=$$(nproc 2>/dev/null || echo 4); cmake --build "$(WIN_BUILD_DIR)" --config "$(BUILD_TYPE)" -j "$$JOBS"'
endif

test-windows: build-windows
ifeq ($(IS_WINDOWS_HOST),)
	@bash -c '$(WIN_ENV_SETUP); ctest --test-dir "$(WIN_BUILD_DIR)" -C "$(BUILD_TYPE)" --output-on-failure'
else
	@bash -c 'ctest --test-dir "$(WIN_BUILD_DIR)" -C "$(BUILD_TYPE)" --output-on-failure'
endif

package-windows: build-windows
	@rm -rf "$(WIN_PACKAGE_STAGE)" "$(WIN_PACKAGE_ARCHIVE)"
	@mkdir -p "$(DIST_DIR)"
ifeq ($(IS_WINDOWS_HOST),)
	@bash -c '$(WIN_ENV_SETUP); cmake --install "$(WIN_BUILD_DIR)" --config "$(BUILD_TYPE)" --prefix "$(WIN_PACKAGE_STAGE)"'
	@bash -c 'if command -v "$(MINGW_PREFIX)-strip" >/dev/null 2>&1 && [ -f "$(WIN_PACKAGE_STAGE)/arcade-lines.exe" ]; then "$(MINGW_PREFIX)-strip" "$(WIN_PACKAGE_STAGE)/arcade-lines.exe"; fi'
	@bash -c '$(WIN_ENV_SETUP); cmake -E chdir "$(DIST_DIR)" cmake -E tar cf "$(notdir $(WIN_PACKAGE_ARCHIVE))" --format=zip "$(notdir $(WIN_PACKAGE_STAGE))"'
else
	@cmake --install "$(WIN_BUILD_DIR)" --config "$(BUILD_TYPE)" --prefix "$(WIN_PACKAGE_STAGE)"
	@bash -c 'if command -v strip >/dev/null 2>&1 && [ -f "$(WIN_BUILD_DIR)/CMakeCache.txt" ] && grep -q "CMAKE_CXX_COMPILER_ID:STRING=GNU" "$(WIN_BUILD_DIR)/CMakeCache.txt" 2>/dev/null && [ -f "$(WIN_PACKAGE_STAGE)/arcade-lines.exe" ]; then strip "$(WIN_PACKAGE_STAGE)/arcade-lines.exe"; fi'
	@cmake -E chdir "$(DIST_DIR)" cmake -E tar cf "$(notdir $(WIN_PACKAGE_ARCHIVE))" --format=zip "$(notdir $(WIN_PACKAGE_STAGE))"
endif
	@echo "Packaged: $(WIN_PACKAGE_ARCHIVE)"

package-all: package
ifeq ($(IS_WINDOWS_HOST),)
	@$(MAKE) package-windows
endif

clean:
	rm -rf "$(BUILD_DIR)" "$(WIN_BUILD_DIR)" "$(DIST_DIR)" src/*.o src/*.d arcade-lines arcade-lines.exe
