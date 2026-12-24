SHELL := /bin/bash

export PICO_SDK_PATH ?= ${HOME}/.raspberry-pi/pico-sdk
export PICO_EXTRAS_PATH ?= ${HOME}/.raspberry-pi/pico-extras
BUILD_DIR := firmware/build

.PHONY: all check-deps setup-sdk build flash clean

all: build

check-deps:
	@echo "Checking prerequisites..."
	@if ! which arm-none-eabi-gcc > /dev/null; then \
		echo "arm-none-eabi-gcc not found. Installing..."; \
		sudo apt update && sudo apt install gcc-arm-none-eabi; \
	fi
	@if ! which cmake > /dev/null; then \
		echo "cmake not found. Installing..."; \
		sudo apt update && sudo apt install cmake; \
	fi
	@if [ ! -d "$(PICO_SDK_PATH)" ]; then \
		echo "Pico SDK not found at $(PICO_SDK_PATH)."; \
		git clone --branch 2.2.0 https://github.com/raspberrypi/pico-sdk.git $(PICO_SDK_PATH); \
		cd $(PICO_SDK_PATH) && git submodule update --init; \
	else \
		echo "Pico SDK found at $(PICO_SDK_PATH)."; \
	fi
	@if [ ! -d "$(PICO_EXTRAS_PATH)" ]; then \
		echo "pico-extras not found at $(PICO_EXTRAS_PATH)."; \
		git clone https://github.com/raspberrypi/pico-extras.git $(PICO_EXTRAS_PATH); \
		cd $(PICO_EXTRAS_PATH) && git checkout 52fd7a786ce47c989afeaee67e0c6aebee56ed2d; \
	else \
		echo "pico-extras found at $(PICO_EXTRAS_PATH)."; \
	fi
	@if ! which picotool > /dev/null; then \
		echo "picotool not found. Cloning and building picotool..."; \
		sudo apt update && sudo apt install libusb-1.0-0-dev; \
		git clone --branch 2.2.0 https://github.com/raspberrypi/picotool.git /tmp/picotool; \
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
		sudo apt update && sudo apt install tio; \
	fi
	@sudo tio /dev/ttyACM0

clean:
	@echo "Cleaning build artifacts..."
	@rm -rf $(BUILD_DIR)
	@# firmware/wavs holds downloaded samples only; do not put
	@# irreplaceable local samples there, clean deletes the folder.
	@rm -rf firmware/wavs
	@rm -f firmware/src/samples.h # legacy location, now generated in build/
	@echo "Clean complete."
