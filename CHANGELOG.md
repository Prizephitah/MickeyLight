# Changelog

All notable changes to this project will be documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.1.0/),
and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [0.1.0] - 2026-12-18

Initial firmware, hardware specification, unit test suite, and containerized build workflow for Mickey Light on the Seeed Studio XIAO nRF52840.

### Added
- **Zigbee 3.0 Router & Zero-Quirk ZHA Integration:**
  - Endpoint 1 (`0x010D` Extended Color Light): On/Off (`StartUpOnOff`), Level Control (`StartUpCurrentLevel`), Color Control (HS, CIE XY, and `2700 K–6500 K` color temperature with `StartUpColorTemperatureMireds`), Identify, Groups, and Scenes.
  - Endpoint 2 (`0x0000` On/Off Switch Client): Sends `Toggle` to coordinator on short button press, surfacing as a stateless `zha_event` in Home Assistant.
  - Endpoint 3 (`0x0002` On/Off Output): Native `switch` entity for **Slow Twinkle** (`30 FPS`, `1 pixel / 250 ms`, randomized position and hue at global brightness).
  - Endpoint 4 (`0x0002` On/Off Output): Native `switch` entity for **Rainbow Chase** (`360° / N` spread at `30°/s` scaled by global brightness).
  - Basic Cluster `sw_ver` (`SWBuildID`) populated automatically from the build version (clamped to ZBOSS's 16-byte ZCL string limit).
- **LED Driving & Pure-Logic Core:**
  - DMA-backed WS2812B driver on `SPI3` (`D4` / `P0.04`) supporting 40 LEDs by default without disrupting 802.15.4 radio timing.
  - Fixed-point integer color math module (ZCL level scaling, HSV, HS, mireds, and CIE 1931 XY to gamma-corrected sRGB).
  - Light state machine defaulting to `2700 K` warm white with mutual exclusivity between effects, auto-power-on, and non-destructive status overlays (pairing blue breathe, factory reset red blink, identify white blink).
  - Debounced NVS persistence (`1000 ms`) with magic/version validation for power-loss state recovery.
  - Active-low GPIO button driver (`D1` / `P0.03`) with `30 ms` debounce, short-press toggle, `5 s` hold pairing mode, and `10 s` hold factory reset.
- **Factory UF2 Bootloader Support & Versioning:**
  - Custom Devicetree flash layout preserving the factory XIAO UF2 bootloader (`0x00000–0x27000` and `0xf4000–0x100000`) alongside NVS and ZBOSS NVRAM partitions for USB-C drag-and-drop flashing.
  - Optional SemVer `VERSION` argument on `make clean-build` (defaulting to compact local-time `dev-YYMMDDHHmmss`), propagating into `dist/mickey_light_<version>.uf2`, the `CONFIG_LOG=y` startup boot log, and Zigbee `sw_ver`.
- **Automated Testing & Containerized Build Tooling:**
  - 21 Ztest unit test cases targeting `native_sim` via `west twister` covering color math, LED effects, light state, button gestures, and Zigbee ZCL adapter logic.
  - Unified Docker environment (`ncs-zigbee v2.0.0` / nRF Connect SDK `v3.4.2` / Zephyr `4.4.2`) and `Makefile` shortcuts (`help`, `setup`, `test`, `build`, `clean-build`, `all`, `clean`, `shell`).
- **Documentation & Licensing:**
  - Complete hardware netlist (`netlist.yaml`), wiring diagram (`img/wiring-diagram.png`), UF2 flashing & manual ZHA test guide (`README.md`), architecture & extension rules (`docs/Architecture.md`), and MIT license (`LICENSE.txt`).
