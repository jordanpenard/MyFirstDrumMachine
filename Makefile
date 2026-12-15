SHELL := /bin/bash

PICO_SDK_PATH ?= ~/Documents/pico-sdk
PICO_EXTRAS_PATH ?= ~/Documents/pico-extras
BUILD_DIR := firmware/build

.PHONY: all check-deps setup-sdk build flash clean

all: build

check-deps:
	@echo "Checking prerequisites..."
	@which arm-none-eabi-gcc > /dev/null || { echo "Error: arm-none-eabi-gcc not found. Please install ARM GNU Toolchain."; exit 1; }
	@which cmake > /dev/null || { echo "Error: cmake not found. Please install CMake."; exit 1; }
	@which ninja > /dev/null || which make > /dev/null || { echo "Error: make or ninja not found."; exit 1; }
	@if [ ! -d "$(PICO_SDK_PATH)" ]; then \
		echo "Pico SDK not found at $(PICO_SDK_PATH). Cloning into /home/jordan/Documents/pico-sdk..."; \
		git clone --branch master https://github.com/raspberrypi/pico-sdk.git $(PICO_SDK_PATH); \
		cd $(PICO_SDK_PATH) && git submodule update --init; \
	else \
		echo "Pico SDK found at $(PICO_SDK_PATH)."; \
	fi
	@if [ ! -d "$(PICO_EXTRAS_PATH)" ]; then \
		echo "pico-extras not found at $(PICO_EXTRAS_PATH). Cloning into /home/jordan/Documents/pico-extras..."; \
		git clone --branch master https://github.com/raspberrypi/pico-extras.git $(PICO_EXTRAS_PATH); \
	else \
		echo "pico-extras found at $(PICO_EXTRAS_PATH)."; \
	fi

setup-sdk: check-deps
	@echo "SDK prerequisites verified."

build: setup-sdk
	@echo "Building firmware..."
	@mkdir -p $(BUILD_DIR)
	@cd $(BUILD_DIR) && cmake -DPICO_SDK_PATH=$(PICO_SDK_PATH) -DPICO_EXTRAS_PATH=$(PICO_EXTRAS_PATH) ..
	@cd $(BUILD_DIR) && make -j$$(nproc)
	@echo "Build complete. UF2 and binaries located in $(BUILD_DIR)/"

flash: build
	@echo "Flashing firmware via picotool (rebooting Pico into BOOTSEL automatically)..."
	@if [ -f "$(BUILD_DIR)/picotool/picotool" ]; then \
		$(BUILD_DIR)/picotool/picotool reboot -f -u || true; \
		sleep 1; \
		$(BUILD_DIR)/picotool/picotool load -f $(BUILD_DIR)/drum_machine.uf2; \
	elif which picotool > /dev/null; then \
		picotool reboot -f -u || true; \
		sleep 1; \
		picotool load -f $(BUILD_DIR)/drum_machine.uf2; \
	else \
		echo "Error: picotool not found. Please ensure picotool is available or flash manually via UF2."; \
		exit 1; \
	fi
	@echo "Flash complete!"

clean:
	@echo "Cleaning build artifacts..."
	@rm -rf $(BUILD_DIR)
	@rm -f firmware/src/samples.h
	@echo "Clean complete."
