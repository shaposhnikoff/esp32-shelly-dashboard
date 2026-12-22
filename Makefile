CONFIG ?= dashboard.config.toml
PORT ?=
PIO ?= uv run pio
CJSON_DIR ?= $(HOME)/.platformio/packages/framework-espidf/components/json/cJSON
LVGL_DIR ?= $(abspath managed_components/lvgl__lvgl)
PORT_ARG = $(if $(PORT),--port "$(PORT)",)
NATIVE = $(CC) -std=c11 -Wall -Wextra -Werror -Isrc

.PHONY: help validate build deploy monitor ports check-device clean test test-python test-native lint preview
help:
	@printf '%s\n' \
	  'make validate' \
	  'make build' \
	  'make deploy PORT=/dev/cu.usbmodem...' \
	  'make check-device PORT=... | monitor PORT=... | ports | clean' \
	  'make test | lint | preview' \
	  'Another config file: CONFIG=path/to/file.toml'
validate:
	uv run python -m tools.dashctl validate "$(CONFIG)"
build:
	uv run python -m tools.dashctl build "$(CONFIG)"
deploy:
	uv run python -m tools.dashctl deploy "$(CONFIG)" $(PORT_ARG)
monitor:
	$(PIO) device monitor $(PORT_ARG) --baud 115200
ports:
	$(PIO) device list
check-device:
	uv run python -m tools.device_check "$(PORT)"
clean:
	DASH_CONFIG="$(abspath $(CONFIG))" $(PIO) run -t clean
test: test-python test-native
test-python:
	uv run pytest
test-native:
	mkdir -p .pio/native
	uv run python -m tools.dashctl generate dashboard.config.example.toml .pio/native/dash_config.h
	$(NATIVE) tests/native/logic_test.c src/dash_logic.c -lm -o .pio/native/logic_test
	.pio/native/logic_test
	$(NATIVE) -I"$(CJSON_DIR)" tests/native/shelly_test.c src/shelly_parse.c "$(CJSON_DIR)/cJSON.c" \
	  -lm -o .pio/native/shelly_test
	.pio/native/shelly_test
	$(NATIVE) -D_POSIX_C_SOURCE=200809L -Dtime=simulated_time -Itests/native/include -I.pio/native \
	  tests/native/network_test.c src/network_time.c -o .pio/native/network_test
	.pio/native/network_test
lint:
	uv run ruff check tools tests
	uv run ruff format --check tools tests
preview:
	cmake -S tools/preview -B .pio/preview -DLVGL_DIR="$(LVGL_DIR)"
	cmake --build .pio/preview --target dash_preview -j 8
	mkdir -p .pio/preview/frames
	cd .pio/preview/frames && ../dash_preview
