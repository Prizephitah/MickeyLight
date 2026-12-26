# Changelog

All notable changes to this project will be documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.1.0/),
and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [0.2.0] - 2026-12-26

First hardware-verified release on Seeed Studio XIAO nRF52840 with Home Assistant ZHA, fixing Zigbee multi-channel discovery, WS2812B signal stability, linear color calibration, and animation pacing.

### Changed
- **Slow Twinkle Effect:** Reworked to trigger a **1–3 LED wave every `2000 ms`**, smoothly breathing each selected pixel down (`800 ms`), swapping to a new random hue at the dark trough, and breathing back up (`800 ms`) with a quadratic gamma curve scaled to Endpoint 1 brightness.
- **Rainbow Chase Effect:** Increased default speed 4× from `30°/s` to **`120°/s`** (`3 s` per full cycle) and widened `MICKEYLIGHT_RAINBOW_SPEED_DPS` range to `1–720`.
- **ZHA Device Identity:** Updated ZCL Basic Cluster `mf_name` to `"Prizephitah"` and `model_id` to `"Mickey Light"`.
- **Documentation & Tooling:** Updated [README.md](README.md) with measured addressable fairy-light current draw (`~0.2 W` idle, `~1.9 W` peak on 10 LEDs at `6500 K` 100%, `~40 mA`/pixel + `50 mA` MCU budget), updated [docs/Architecture.md](docs/Architecture.md) for `I2S0` and linear RGB output, and ignored `.agents/` in `.gitignore`.

### Fixed
- **Zigbee Discovery on Non-Channel-16 Networks:** Enabled `CONFIG_ZIGBEE_CHANNEL_SELECTION_MODE_MULTI=y` (scanning channels 11–26 instead of Channel 16 only), aligned `CONFIG_ZIGBEE_SCENES_ENDPOINT=1`, and added BDB commissioning signal/channel logs in `src/zigbee_app.c`.
- **WS2812B Signal Stability & Lingering Green First LED:** Switched the LED strip driver from `SPI3` (`worldsemi,ws2812-spi`) to `I2S0` (`worldsemi,ws2812-i2s`, exact `800 kHz` / `1.25 µs` timing with `500 µs` DMA reset padding on `D4` / `P0.04`) and disabled `xiao_ble`'s default `i2c1` node contending for `P0.04`. Eliminates LED #1 staying green when off, animation flickering, and color bit corruption.
- **Pairing Animation Pacing:** Changed `LED_STATUS_PAIRING` from a 1 s linear ramp to a smooth **2000 ms** quadratic gamma-curved blue breathe (`4..255`).
- **Warm White & XY Color Accuracy:** Replaced sRGB warm-white targets with linear-PWM WS2812B anchors (`6500 K`, `4000 K`, `2700 K`, `2000 K`) and removed sRGB gamma encoding from `color_xy_to_rgb()` so `2700 K` renders true warm white and ZHA color wheel picks stay saturated.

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
