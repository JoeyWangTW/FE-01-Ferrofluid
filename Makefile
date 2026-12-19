PORT ?= /dev/cu.usbmodem1101
BUILD ?= $(CURDIR)/build
BOARD := esp32:esp32:esp32s3:USBMode=default,CDCOnBoot=default,FlashSize=16M,PSRAM=opi,PartitionScheme=app3M_fat9M_16MB

.PHONY: build flash preview test
build:
	arduino-cli compile --fqbn "$(BOARD)" --build-path "$(BUILD)/interface" Ferrofluid

flash: build
	arduino-cli upload --fqbn "$(BOARD)" --port "$(PORT)" --input-dir "$(BUILD)/interface" Ferrofluid

test:
	mkdir -p "$(BUILD)"
	$(CXX) -std=c++17 -O2 -Wall -Wextra -I Ferrofluid tools/test.cpp -o "$(BUILD)/test"
	"$(BUILD)/test"
	$(CXX) -std=c++17 -O2 -Wall -Wextra -I Ferrofluid tools/interface_test.cpp -o "$(BUILD)/interface_test"
	"$(BUILD)/interface_test"

preview:
	mkdir -p "$(BUILD)"
	$(CXX) -std=c++17 -O2 -Wall -Wextra -I Ferrofluid tools/preview.cpp -o "$(BUILD)/preview"
	"$(BUILD)/preview" "$(BUILD)/groove.pcm" > "$(BUILD)/frames.rgb"
	ffmpeg -loglevel error -y -f rawvideo -pix_fmt rgb565be -s 240x320 -r 25 -i "$(BUILD)/frames.rgb" -f s16le -ar 16000 -ac 1 -i "$(BUILD)/groove.pcm" -c:a aac -b:a 64k -c:v libx264 -vf transpose=2,scale=640:480:flags=lanczos -pix_fmt yuv420p -crf 15 -movflags +faststart "$(BUILD)/preview.mp4"

APP := $(CURDIR)/Ferrofluid Sidechain.app
.PHONY: sidechain
sidechain:
	mkdir -p "$(APP)/Contents/MacOS"
	cp Sidechain/Info.plist "$(APP)/Contents/"
	clang++ -std=c++17 -O2 -Wall -Wextra -fobjc-arc -mmacosx-version-min=14.2 -I Ferrofluid Sidechain/Audio.mm -framework Cocoa -framework AVFoundation -framework CoreAudio -o "$(APP)/Contents/MacOS/Ferrofluid"
	codesign --force --sign - "$(APP)"
