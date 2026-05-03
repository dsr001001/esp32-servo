# ESP32 Arduino sketch build + upload
# Usage:
#   make compile SKETCH=gradual_sweep_servo
#   make upload  SKETCH=gradual_sweep_servo PORT=/dev/ttyUSB0
#   make flash   SKETCH=gradual_sweep_servo PORT=/dev/ttyUSB0
#   make ota     SKETCH=prog6_ota IP=192.168.x.x
#   make new     SKETCH=my_sketch
#   make list

ARDUINO15   := $(HOME)/.arduino15
ESP32_PKG   := $(ARDUINO15)/packages/esp32
ESP32_VER   := 3.3.8
ESPTOOL     := $(ESP32_PKG)/tools/esptool_py/5.2.0/esptool
BOOT_APP0   := $(ESP32_PKG)/hardware/esp32/$(ESP32_VER)/tools/partitions/boot_app0.bin
ESPOTA      := $(ESP32_PKG)/hardware/esp32/$(ESP32_VER)/tools/espota.py
FQBN        := esp32:esp32:esp32
BAUD        := 460800
PORT        ?= /dev/ttyUSB0
IP          ?= (not set)

SKETCH_DIR  := $(CURDIR)/sketches
BUILD_DIR   := $(CURDIR)/build

.PHONY: compile upload flash ota new list clean help

help:
	@echo "Targets:"
	@echo "  compile SKETCH=<name>            - compile sketch"
	@echo "  upload  SKETCH=<name> [PORT=...] - upload pre-compiled sketch"
	@echo "  flash   SKETCH=<name> [PORT=...] - compile then upload"
	@echo "  new     SKETCH=<name>            - create new blank sketch"
	@echo "  list                             - list available sketches"
	@echo "  ota     SKETCH=<name> IP=<addr>  - compile then upload over WiFi"
	@echo "  clean   SKETCH=<name>            - remove build artefacts"
	@echo ""
	@echo "Default PORT: $(PORT)"

list:
	@ls $(SKETCH_DIR)

compile:
ifndef SKETCH
	$(error SKETCH is required, e.g. make compile SKETCH=gradual_sweep_servo)
endif
	@echo "==> Compiling $(SKETCH) ..."
	@mkdir -p $(BUILD_DIR)/$(SKETCH)
	@cp -f $(CURDIR)/secrets.h $(SKETCH_DIR)/$(SKETCH)/secrets.h
	arduino-builder \
		-compile \
		-fqbn "$(FQBN)" \
		-hardware /usr/share/arduino/hardware \
		-hardware $(ARDUINO15)/packages \
		-tools $(ARDUINO15)/packages \
		-libraries $(HOME)/Arduino/libraries \
		-build-path $(BUILD_DIR)/$(SKETCH) \
		$(SKETCH_DIR)/$(SKETCH)/$(SKETCH).ino
	@echo "==> Build artefacts in $(BUILD_DIR)/$(SKETCH)/"

upload:
ifndef SKETCH
	$(error SKETCH is required)
endif
	@echo "==> Uploading $(SKETCH) to $(PORT) ..."
	$(ESPTOOL) \
		--chip esp32 \
		--port $(PORT) \
		--baud $(BAUD) \
		--before default-reset \
		--after hard-reset \
		write-flash -z \
		--flash-mode keep --flash-freq keep --flash-size keep \
		0x1000  $(BUILD_DIR)/$(SKETCH)/$(SKETCH).ino.bootloader.bin \
		0x8000  $(BUILD_DIR)/$(SKETCH)/$(SKETCH).ino.partitions.bin \
		0xe000  $(BOOT_APP0) \
		0x10000 $(BUILD_DIR)/$(SKETCH)/$(SKETCH).ino.bin
	@echo "==> Upload complete."

flash: compile upload

ota: compile
ifndef IP
	$(error IP is required, e.g. make ota SKETCH=prog6_ota IP=192.168.1.42)
endif
	@echo "==> OTA upload of $(SKETCH) to $(IP) ..."
	python3 $(ESPOTA) -i $(IP) -f $(BUILD_DIR)/$(SKETCH)/$(SKETCH).ino.bin
	@echo "==> OTA upload complete."

new:
ifndef SKETCH
	$(error SKETCH is required, e.g. make new SKETCH=my_sketch)
endif
	@mkdir -p $(SKETCH_DIR)/$(SKETCH)
	@[ -f $(SKETCH_DIR)/$(SKETCH)/$(SKETCH).ino ] && \
		echo "Sketch already exists: $(SKETCH_DIR)/$(SKETCH)/$(SKETCH).ino" || \
	( printf '#include <ESP32Servo.h>\n\nServo myservo;\n\nvoid setup() {\n  myservo.setPeriodHertz(50);\n  myservo.attach(13, 500, 2400);\n}\n\nvoid loop() {\n  // your code here\n}\n' \
		> $(SKETCH_DIR)/$(SKETCH)/$(SKETCH).ino && \
	  echo "Created $(SKETCH_DIR)/$(SKETCH)/$(SKETCH).ino" )

clean:
ifndef SKETCH
	$(error SKETCH is required)
endif
	rm -rf $(BUILD_DIR)/$(SKETCH)
	@echo "==> Cleaned build/$(SKETCH)"
