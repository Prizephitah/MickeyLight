.PHONY: help setup test build clean-build all clean shell
.DEFAULT_GOAL := help

VERSION ?=
DEV_VERSION := dev-$(shell date +%y%m%d%H%M%S)

ifneq ($(VERSION),)
ifneq ($(words $(VERSION)),1)
$(error Invalid VERSION '$(VERSION)': must not contain whitespace)
endif
ifeq ($(shell printf '%s' '$(VERSION)' | grep -Eq '^[0-9]+\.[0-9]+\.[0-9]+(-[0-9A-Za-z-]+(\.[0-9A-Za-z-]+)*)?(\+[0-9A-Za-z-]+(\.[0-9A-Za-z-]+)*)?$$' && echo ok),)
$(error Invalid VERSION '$(VERSION)'. Expected SemVer, e.g. 0.1.0 or 0.1.0-rc.1)
endif
CLEAN_CMAKE_ARGS := -- -DMICKEYLIGHT_VERSION=$(VERSION)
BUILD_CMAKE_ARGS := -- -DMICKEYLIGHT_VERSION=$(VERSION)
else
CLEAN_CMAKE_ARGS := -- -DMICKEYLIGHT_VERSION=$(DEV_VERSION)
ifeq ($(wildcard build/CMakeCache.txt),)
BUILD_CMAKE_ARGS := -- -DMICKEYLIGHT_VERSION=$(DEV_VERSION)
else
BUILD_CMAKE_ARGS :=
endif
endif

help:
	@echo "Mickey Light - Available targets:"
	@echo "  make setup                       Build Docker image and initialize NCS + Zigbee workspace"
	@echo "  make test                        Run Ztest unit tests on native_sim via Twister"
	@echo "  make build                       Incremental firmware build -> dist/mickey_light_<ver>.uf2"
	@echo "  make clean-build [VERSION=x.y.z] Pristine build (defaults to dev-YYMMDDHHmmss)"
	@echo "  make all                         Run unit tests then build firmware"
	@echo "  make clean                       Remove build/, dist/, and twister-out* artifacts"
	@echo "  make shell                       Open an interactive shell inside the dev container"

setup:
	docker compose build
	docker compose run --rm dev bash /workspace/app/docker/init-ncs.sh

test:
	docker compose run --rm dev west twister -T tests -p native_sim -v --inline-logs

build:
	docker compose run --rm dev west build --no-sysbuild -b xiao_ble/nrf52840 $(BUILD_CMAKE_ARGS)

clean-build:
	docker compose run --rm dev west build --no-sysbuild -b xiao_ble/nrf52840 -p always $(CLEAN_CMAKE_ARGS)

all: test build

clean:
	rm -rf build dist twister-out*

shell:
	docker compose run --rm dev bash
