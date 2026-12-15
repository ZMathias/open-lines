BUILD_DIR ?= build
BUILD_TYPE ?= Release
ENV_SETUP := if [ -f tools/build-env.sh ]; then . ./tools/build-env.sh; fi

.PHONY: all configure build test run hd-assets clean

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

clean:
	rm -rf "$(BUILD_DIR)" src/*.o src/*.d arcade-lines
