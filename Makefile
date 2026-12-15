BUILD_DIR ?= build
BUILD_TYPE ?= Release
DIST_DIR ?= dist
PACKAGE_NAME ?= arcade-lines-2x
PACKAGE_ARCH := $(shell uname -m)
PACKAGE_STAGE := $(DIST_DIR)/$(PACKAGE_NAME)
PACKAGE_ARCHIVE := $(DIST_DIR)/$(PACKAGE_NAME)-linux-$(PACKAGE_ARCH).tar.gz
ENV_SETUP := if [ -f tools/build-env.sh ]; then . ./tools/build-env.sh; fi

.PHONY: all configure build test run hd-assets package clean

all: build

configure:
	@bash -c '$(ENV_SETUP); GEN=""; if command -v ninja >/dev/null 2>&1; then GEN="-G Ninja"; fi; cmake -S . -B "$(BUILD_DIR)" $$GEN -DCMAKE_BUILD_TYPE="$(BUILD_TYPE)"'

build:
	@if [ ! -f "$(BUILD_DIR)/CMakeCache.txt" ]; then $(MAKE) configure; fi
	@bash -c '$(ENV_SETUP); JOBS=$$(nproc 2>/dev/null || echo 4); cmake --build "$(BUILD_DIR)" -j "$$JOBS"'

test: build
	@bash -c '$(ENV_SETUP); ctest --test-dir "$(BUILD_DIR)" --output-on-failure'

run: build
	@bash -c '$(ENV_SETUP); exec "./$(BUILD_DIR)/arcade-lines"'

hd-assets:
	python3 tools/build_hd_assets.py

package: build
	@rm -rf "$(PACKAGE_STAGE)" "$(PACKAGE_ARCHIVE)"
	@mkdir -p "$(PACKAGE_STAGE)/assets"
	@cp "$(BUILD_DIR)/arcade-lines" "$(PACKAGE_STAGE)/arcade-lines"
	@if command -v strip >/dev/null 2>&1; then strip "$(PACKAGE_STAGE)/arcade-lines"; fi
	@cp -a assets/hd_2x "$(PACKAGE_STAGE)/assets/hd_2x"
	@cp -a assets/fonts "$(PACKAGE_STAGE)/assets/fonts"
	@cp LICENSE README.md "$(PACKAGE_STAGE)/"
	@tar -C "$(DIST_DIR)" -czf "$(PACKAGE_ARCHIVE)" "$(PACKAGE_NAME)"
	@echo "Packaged: $(PACKAGE_ARCHIVE)"

clean:
	rm -rf "$(BUILD_DIR)" "$(DIST_DIR)" src/*.o src/*.d arcade-lines
