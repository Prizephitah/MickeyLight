.PHONY: help setup test build clean-build all clean shell
.DEFAULT_GOAL := help

help:
	@echo "Mickey Light - Available targets:"
	@echo "  make setup        Build Docker image and initialize NCS + Zigbee workspace"
	@echo "  make test         Run Ztest unit tests on native_sim via Twister"
	@echo "  make build        Incremental firmware build -> dist/mickey_light.uf2"
	@echo "  make clean-build  Pristine firmware build (-p always) -> dist/mickey_light.uf2"
	@echo "  make all          Run unit tests then build firmware"
	@echo "  make clean        Remove build/, dist/, and twister-out* artifacts"
	@echo "  make shell        Open an interactive shell inside the dev container"

setup:
	docker compose build
	docker compose run --rm dev bash /workspace/app/docker/init-ncs.sh

test:
	docker compose run --rm dev west twister -T tests -p native_sim -v --inline-logs

build:
	docker compose run --rm dev west build --no-sysbuild -b xiao_ble/nrf52840

clean-build:
	docker compose run --rm dev west build --no-sysbuild -b xiao_ble/nrf52840 -p always

all: test build

clean:
	rm -rf build dist twister-out*

shell:
	docker compose run --rm dev bash
