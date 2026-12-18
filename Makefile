SHELL := /bin/bash

export PICO_SDK_PATH ?= ${HOME}/.raspberry-pi/pico-sdk
export PICO_EXTRAS_PATH ?= ${HOME}/.raspberry-pi/pico-extras
BUILD_DIR := firmware/build

.PHONY: all check-deps setup-sdk build flash clean

all: build

check-deps:
	@echo "Checking prerequisites..."
	@which arm-none-eabi-gcc > /dev/null || { echo "Error: arm-none-eabi-gcc not found. Please install ARM GNU Toolchain."; exit 1; }
	@which cmake > /dev/null || { echo "Error: cmake not found. Please install CMake."; exit 1; }
	@which ninja > /dev/null || which make > /dev/null || { echo "Error: make or ninja not found."; exit 1; }
	@if [ ! -d "$(PICO_SDK_PATH)" ]; then \
		echo "Pico SDK not found at $(PICO_SDK_PATH)."; \
		git clone --branch master https://github.com/raspberrypi/pico-sdk.git $(PICO_SDK_PATH); \
		cd $(PICO_SDK_PATH) && git submodule update --init; \
	else \
		echo "Pico SDK found at $(PICO_SDK_PATH)."; \
	fi
	@if [ ! -d "$(PICO_EXTRAS_PATH)" ]; then \
		echo "pico-extras not found at $(PICO_EXTRAS_PATH)."; \
		git clone --branch master https://github.com/raspberrypi/pico-extras.git $(PICO_EXTRAS_PATH); \
	else \
		echo "pico-extras found at $(PICO_EXTRAS_PATH)."; \
	fi
	@if ! which picotool > /dev/null; then \
		echo "picotool not found. Cloning and building picotool..."; \
		sudo apt update && sudo apt install libusb-1.0-0-dev; \
		git clone --branch master https://github.com/raspberrypi/picotool.git /tmp/picotool; \
		mkdir -p /tmp/picotool/build; \
		cd /tmp/picotool/build && cmake -DPICO_SDK_PATH=$(PICO_SDK_PATH) .. && make -j$$(nproc); \
		sudo make install; \
		rm -rf /tmp/picotool; \
	fi

setup-sdk: check-deps
	@echo "SDK prerequisites verified."

build: setup-sdk
	@echo "Building firmware..."
	@mkdir -p $(BUILD_DIR)
	@cd $(BUILD_DIR) && cmake -DPICO_SDK_PATH=$(PICO_SDK_PATH) -DPICO_EXTRAS_PATH=$(PICO_EXTRAS_PATH) ..
	@cd $(BUILD_DIR) && make -j$$(nproc)
	@echo "Build complete. UF2 and binaries located in $(BUILD_DIR)/"

flash:
	@echo "Flashing firmware via picotool..."
	@sudo picotool load -f $(BUILD_DIR)/drum_machine.uf2
	@echo "Flash complete!"

debug:
	@if ! which tio > /dev/null; then \
		echo "tio not found. Installing..."; \
		sudo apt update && sudo apt install tio
	@sudo tio /dev/ttyACM0

clean:
	@echo "Cleaning build artifacts..."
	@rm -rf $(BUILD_DIR)
	@rm -rf firmware/wavs
	@rm -f firmware/src/samples.h
	@echo "Clean complete."
