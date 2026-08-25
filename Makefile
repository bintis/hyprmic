BUILD_DIR ?= build
BUILD_TYPE ?= Release

.PHONY: all configure build clean install

all: build

configure:
	cmake -S . -B $(BUILD_DIR) -DCMAKE_BUILD_TYPE=$(BUILD_TYPE)

build: configure
	cmake --build $(BUILD_DIR) -j$${JOBS:-$$(nproc)}

clean:
	rm -rf $(BUILD_DIR)

install: build
	cmake --install $(BUILD_DIR)
