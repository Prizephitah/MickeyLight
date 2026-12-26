# Mickey Light Firmware Architecture

This document captures the architectural decisions made during the implementation of **Mickey Light**, how the codebase is structured, why each choice was made, and the rules contributors must follow so new features stay coherent and testable.

---

## 1. Core Design Philosophy: Pure Logic vs. Hardware/Radio Glue

Embedded Zephyr + ZBOSS Zigbee builds require the ARM cross-compiler and Nordic's radio stack, which cannot run natively in host unit tests. To keep iteration fast and catch bugs deterministically, the codebase is split into two strict layers:

```mermaid
flowchart LR
    subgraph PureLogic["Pure C Layer (Tested on host via Ztest / native_sim)"]
        CM["color_math.c/.h<br/>2700K-6500K, HS, XY -> RGB"]
        LE["led_effects.c/.h<br/>Solid, Twinkle, Rainbow, Status Overlays"]
        LS["light_state.c/.h<br/>Master On/Off, Defaults, Exclusivity, NVS Model"]
        BL["button_logic.c/.h<br/>Debounce, Short, 5s Pair, 10s Reset"]
        ZA["zigbee_adapter.c/.h<br/>ZCL <-> light_state Translation & Snapshots"]
    end

    subgraph Glue["Hardware & ZBOSS Layer (Compiled for xiao_ble/nrf52840)"]
        LHW["led_hw.c/.h<br/>30 FPS workqueue + I2S0 ws2812-i2s"]
        BHW["button_hw.c/.h<br/>GPIO D1 IRQ + 15 ms poll workqueue"]
        NVS["nvs_store.c/.h<br/>Zephyr settings / NVS debounced store"]
        ZBA["zigbee_app.c/.h<br/>ZBOSS Router + EP1..EP4"]
        MAIN["main.c<br/>System wiring + state_lock mutex"]
    end

    ZBA <--> ZA
    ZA <--> LS
    BL --> LS
    BHW --> BL
    LS --> LE
    CM --> LE
    LE --> LHW
    LS <--> NVS
    MAIN --- ZBA
    MAIN --- LHW
    MAIN --- BHW
    MAIN --- NVS
```

- **Pure C Layer (`src/color_math.*`, `src/led_effects.*`, `src/light_state.*`, `src/button_logic.*`, `src/zigbee_adapter.*`):**
  - Contains **no** direct calls to Zephyr hardware drivers, NVS flash, `k_uptime_get_32()`, or ZBOSS (`zboss_api.h`).
  - Receives timestamps (`now_ms`), PRNG sources (`led_rng_fn`), and persistence/notification callbacks (`struct light_state_ops`) via explicit parameters or structs.
  - Compiles and runs directly on `native_sim` using Zephyr `Ztest` + `west twister`.
- **Hardware & Radio Glue Layer (`src/led_hw.*`, `src/button_hw.*`, `src/nvs_store.*`, `src/zigbee_app.*`, `src/main.c`):**
  - Thin adapters connecting Zephyr subsystems (`I2S0` LED strip, `GPIO`, `settings/NVS`, `ZBOSS`) to the pure modules.
  - Synchronizes shared `light_state_ctx` access across workqueues/callbacks with `state_lock` (`k_mutex` in [main.c](../src/main.c)).

---

## 2. Repository Structure

| Path | Purpose |
| :--- | :--- |
| [CMakeLists.txt](../CMakeLists.txt) | Application CMake build; injects `MICKEYLIGHT_VERSION_STR` / `MICKEYLIGHT_SW_VER_STR` and copies `build/zephyr/mickey_light.uf2` to `dist/mickey_light_<version>.uf2` via `copy_uf2_to_dist`. |
| [Kconfig](../Kconfig) | Project configuration defaults (`MICKEYLIGHT_LED_COUNT=40`, `FPS=30`, `TWINKLE_INTERVAL_MS=2000`, `RAINBOW_SPEED_DPS=120`). |
| [prj.conf](../prj.conf) | Enables `CONFIG_KERNEL_BIN_NAME="mickey_light"`, I2S WS2812B driver, NVS settings, and ZBOSS Zigbee 3.0 Router. |
| [boards/xiao_ble_nrf52840.overlay](../boards/xiao_ble_nrf52840.overlay) | Pin muxing (`D4` I2S0 SDOUT with `i2c1` disabled, `D1` active-low pull-up button), `worldsemi,ws2812-i2s` timing, and flash partitions. |
| [include/zb_extended_color_light.h](../include/zb_extended_color_light.h) | ZBOSS HA Extended Color Light (`0x010D`) cluster list and endpoint descriptor macros. |
| [src/](../src) | Firmware source modules (pure logic + hardware/Zigbee glue). |
| [tests/](../tests) | `Ztest` unit test suites targeting `native_sim` via `west twister`. |
| [docker/](../docker) & [docker-compose.yml](../docker-compose.yml) | Unified Ubuntu 24.04 container + persistent `mickeylight-ncs` volume for `ncs-zigbee` (`v2.0.0`), Python `.venv`, and Zephyr SDK. |
| [Makefile](../Makefile) | Standard shortcuts (`help`, `setup`, `test`, `build`, `clean-build [VERSION=x.y.z]`, `all`, `clean`, `shell`). |
| [netlist.yaml](../netlist.yaml) & [img/wiring-diagram.png](../img/wiring-diagram.png) | Hardware netlist specification and schematic diagram. |

---

## 3. Key Architectural Decisions & Rationale

### 3.1 Unified Build & Test Container
- **Decision:** Use a single Docker image ([Dockerfile](../docker/Dockerfile)) and persistent Docker volume (`mickeylight-ncs` mounted at `/opt/ncs`) for both `native_sim` unit tests and `xiao_ble/nrf52840` firmware builds.
- **Why:** Both workflows depend on the same Zephyr (`v4.4.2`) / NCS (`v3.4.2` + `ncs-zigbee v2.0.0`) tree, Python packages (`/opt/ncs/.venv`), and Zephyr SDK (`/opt/ncs/zephyr-sdk`). Keeping them in one volume eliminates toolchain drift and keeps the host OS clean.

### 3.2 Factory UF2 Bootloader Preservation & Flash Layout
- **Decision:** Build with `--no-sysbuild` using Devicetree fixed partitions (`CONFIG_USE_DT_CODE_PARTITION=y`, `CONFIG_BUILD_OUTPUT_UF2=y`) in [boards/xiao_ble_nrf52840.overlay](../boards/xiao_ble_nrf52840.overlay) instead of erasing the factory UF2 bootloader.
- **Flash map (`flash0`, 1 MB):**
  - `0x00000–0x27000` (`156 KB`): `reserved_partition_0` (SoftDevice/MBR reserved, read-only)
  - `0x27000–0xe9000` (`776 KB`): `code_partition` (Mickey Light application)
  - `0xe9000–0xeb000` (`8 KB`): `storage_partition` (Zephyr NVS settings)
  - `0xeb000–0xec000` (`4 KB`): `zboss_product_config`
  - `0xec000–0xf4000` (`32 KB`): `zboss_nvram` (Zigbee network/binding state)
  - `0xf4000–0x100000` (`48 KB`): `boot_partition` (factory UF2 bootloader, read-only)
- **Why:** Allows USB-C drag-and-drop flashing (`dist/mickey_light_<version>.uf2`) from any OS without an external J-Link/SWD probe, while giving `ncs-zigbee` the mandatory `zboss_nvram` and `zboss_product_config` partitions required when Partition Manager is disabled.
- **Versioning (`VERSION` / `dev-YYMMDDHHmmss`):** `make clean-build VERSION=0.1.0` injects SemVer into the UF2 filename, startup log, and ZCL Basic `sw_ver`. When `VERSION` is omitted, `Makefile` generates a compact local-time `dev-YYMMDDHHmmss` tag (16 chars exact, fitting ZBOSS's `sw_ver[17]` buffer) and `clean-build` preserves prior files in `dist/` (overwriting only exact filename matches).

### 3.3 Hardware Pinning & DMA LED Driving
- **Decision:** Drive WS2812B LEDs via `&i2s0` (`worldsemi,ws2812-i2s`, `3.2 MHz` / `800 kHz` exact `1.25 µs` bit period, `reset-delay = 500 µs`) with `I2S_SDOUT` on **`D4` (`P0.04`)** (disabling default `&i2c1`, which otherwise claims `P0.04`/`P0.05` on `xiao_ble`), and wire the button active-low with `internal_pullup` on **`D1` (`P0.03`)**.
- **Why:**
  - `D0` (`P0.02`) is marked *"Standard drive, low frequency I/O only"* in the nRF52840 specification due to 2.4 GHz RF proximity; moving `LED_DATA` to `D4` (`P0.04`) protects Zigbee router RF sensitivity.
  - `I2S0` EasyDMA produces exact `800 kHz` (`312.5 ns` zero / `937.5 ns` one) timing with automatic DMA pre-data and post-data zero padding (eliminating first-LED glitches and animation flickering seen on `SPI3`), never disables interrupts (preserving strict 802.15.4 timing), and routes dummy `I2S_SCK_M`/`I2S_LRCK_M` to unconnected internal XIAO pads (`P1.05`, `P1.06`).
  - Active-low switching to `GND` avoids routing `3V3` out to a mechanical switch.

### 3.4 Integer Color Math & Effect Rendering
- **Decision:** All color conversions in [color_math.c](../src/color_math.c) use integer / 64-bit fixed-point arithmetic outputting linear-PWM RGB directly for WS2812B LEDs (no `<math.h>`/`libm`).
- **Why:** Produces bit-identical results across `x86_64` (`native_sim`) and ARM Cortex-M4F with minimal code size and zero floating-point library dependencies.
- **Effects & Overlays ([led_effects.c](../src/led_effects.c)):**
  - **Slow Twinkle:** Stores per-pixel hues and starts a smooth `1600 ms` breathing transition (fade down → swap hue → fade up) on **1–3 random pixels every `2000 ms`** (`30 FPS` loop), randomizing position and hue at `100%` saturation scaled by Endpoint 1's global `Level Control`.
  - **Rainbow Chase:** `360° / N` spread advancing at `120°/s` (`3 s` cycle) scaled by global brightness.
  - **Status Overlays:** Pairing (blue breathe), Factory Reset (red blink), and Identify (white blink) override output temporarily without mutating `light_state`.

### 3.5 Persistence, Debouncing & Thread Safety
- **Decision:** [nvs_store.c](../src/nvs_store.c) debounces NVS writes by `1000 ms` and [light_state.c](../src/light_state.c) validates loaded blobs with `LIGHT_STATE_MAGIC` (`"MLST"`) + `LIGHT_STATE_VERSION`.
- **Why:** Protects flash endurance when dragging Home Assistant brightness/color sliders, and prevents corrupt or stale flash data from causing invalid states on boot (safely falling back to `2700 K` warm white).
- **Naming note:** The module is named `nvs_store` (rather than `settings_store`) because Zephyr's internal settings subsystem already defines `settings_store_init()`.

### 3.6 Zero-Quirk ZHA Zigbee Model (4 Endpoints)
- **Decision:** Expose 4 standard Home Assistant Profile (`0x0104`) endpoints in [zigbee_app.c](../src/zigbee_app.c):
  - **EP 1 (`0x010D` Extended Color Light):** `light` entity (`Basic`, `Identify`, `Groups`, `Scenes`, `On/Off` + `StartUpOnOff`, `Level Control` + `StartUpCurrentLevel`, `Color Control` HS/XY/CT + `StartUpColorTemperatureMireds`).
  - **EP 2 (`0x0000` On/Off Switch Client):** Sends `Toggle` (`0x0006`) to coordinator `0x0000` EP 1 on short button press, surfacing as a stateless `zha_event` in Home Assistant.
  - **EP 3 (`0x0002` On/Off Output):** Native `switch` entity for *Slow Twinkle*.
  - **EP 4 (`0x0002` On/Off Output):** Native `switch` entity for *Rainbow Chase*.
- **Why:** Standard ZCL endpoints work out of the box in Home Assistant ZHA with **zero custom Python quirks**. Mutual exclusivity and auto-power-on are enforced in `light_state` and synced back to ZBOSS attributes via `sync_zboss_attrs_cb`.
- **ZBOSS C macro note:** `ZB_HA_DECLARE_ON_OFF_OUTPUT_EP` calls `ZB_DECLARE_SIMPLE_DESC(5, 0)` internally, which causes a struct redefinition error if invoked twice in the same `.c` file; EP 4 reuses `ZB_AF_SIMPLE_DESC_TYPE(5, 0)` directly instead.

---

## 4. Rules for Extending the Codebase

1. **Preserve the Pure-Logic Boundary:**
   - New algorithms, state transitions, or protocol translators must live in hardware-free `.c/.h` modules under `src/` and accept time, RNG, and I/O via function arguments or callback structs.
   - Do **not** include `<zephyr/drivers/...>` or `<zboss_api.h>` in any module tested by `tests/`.
2. **Require Ztest Coverage for All Logic Changes:**
   - Add or update corresponding tests under `tests/src/test_<module>.c` and register sources in both [CMakeLists.txt](../CMakeLists.txt) and [tests/CMakeLists.txt](../tests/CMakeLists.txt).
   - Both `make test` (`21/21`+ passing) and `make build` (or `make clean-build`) must succeed before committing.
3. **Keep Workqueues Non-Blocking & Thread-Safe:**
   - Never use busy-wait delays or disable interrupts for LED/button timing (protects ZBOSS 802.15.4 scheduling).
   - Always acquire `state_lock` before reading or mutating `app_state` (`light_state_ctx`), and avoid holding `state_lock` across blocking flash or ZBOSS calls.
4. **Adding a New Light Effect:**
   - Add the mode enum and renderer in [led_effects.h](../src/led_effects.h) / [led_effects.c](../src/led_effects.c) + deterministic Ztest cases.
   - Update `light_state_set_effect_switch()` and `zigbee_adapter` + unit tests (incrementing `LIGHT_STATE_VERSION` if `struct light_state_data` layout changes).
   - Add an endpoint in [zigbee_app.c](../src/zigbee_app.c) reusing `ZB_AF_SIMPLE_DESC_TYPE(5, 0)` (no duplicate `ZB_DECLARE_SIMPLE_DESC`), update `ZBOSS_DECLARE_DEVICE_CTX_*_EP`, and wire `sync_zboss_attrs_cb`.
5. **Respect Flash Partition, Pin, and Naming Constraints:**
   - Never alter `reserved_partition_0` (`0x0..0x27000`) or `boot_partition` (`0xf4000..0x100000`) in [boards/xiao_ble_nrf52840.overlay](../boards/xiao_ble_nrf52840.overlay).
   - Keep `CONFIG_MICKEYLIGHT_LED_COUNT` ([Kconfig](../Kconfig)) aligned with `chain-length` in [boards/xiao_ble_nrf52840.overlay](../boards/xiao_ble_nrf52840.overlay) when finalizing the LED count, and update the 5 V PSU budget in [README.md](../README.md) and [netlist.yaml](../netlist.yaml).
   - Never introduce symbols colliding with Zephyr internals (e.g., `settings_store_*`).
   - Keep `build/`, `dist/`, and `twister-out*` untracked via [.gitignore](../.gitignore).
