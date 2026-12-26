# Mickey Light

This project is about building a Zigbee smart light around the Seeed Studio XIAO nRF52840 microcontroller, designed to be adopted in Home Assistant via the ZHA integration.

## Functionality

### Power & Startup Behavior
- The light is powered via a mounted USB-C socket (`usb_socket`) requesting 5 V (via 5.1 kΩ `Rd` pull-downs on CC1/CC2; 4.7 kΩ with 1% tolerance is fine if 5.1 kΩ is unavailable).
- **Power Warning:** Never supply power to the mounted `usb_socket` and the XIAO's onboard USB-C port at the same time. The XIAO's `5V` pin is wired directly to its onboard USB-C `VBUS` without a blocking diode, so powering both simultaneously will back-feed 5 V into the host/charger.
- **Power Budget:** The exact WS2812B LED count is not finalized yet (provisional: 40 pixels in [netlist.yaml](netlist.yaml)). Bench measurements on 10 addressable fairy-light ("seed pixel") LEDs draw `~0.2 W` (`~40 mA`) idle (MCU + Zigbee router) and `~1.9 W` (`~380 mA`) max at `6500 K` 100% (`~34 mA`/pixel); budget **`~40 mA`/pixel + `50 mA` MCU** with safety margin (e.g., `5 V / 2 A` for 40 fairy-light pixels, up to `~60 mA`/pixel if using a standard 5050 WS2812B strip). The final 5 V PSU rating will be locked once the exact LED count is confirmed.
- **Initial Default & Power-Loss Recovery:** On first boot / factory default (with no saved state), the light turns on in warm white (**2700 K**, approximated via RGB). After a state has been set, power-loss recovery restores the **last defined light setting** (On/Off, brightness, and color).

### Button, Commissioning, & Status Feedback
- The momentary button is active-low (`D1` with internal pull-up to `3V3`, switched to `GND`).
- **Short press:** Toggles the light on and off (turning on at the last defined light setting) and reports both the updated light state and button press event to Home Assistant.
- **Hold 5 s:** Enters Zigbee pairing / commissioning mode (e.g., indicated by pulsing blue on the LED strip / onboard LED).
- **Hold 10 s:** Performs a Zigbee factory reset and re-enters pairing mode (indicated by a distinct flash sequence).
- **Identify:** Zigbee `Identify` commands flash/pulse the light for visual confirmation in ZHA.

### Zigbee & ZHA Integration
The device operates as a **Zigbee 3.0 Router** (mains/USB-powered).

#### Endpoint 1 - Extended Color Light, `0x010D`
Exposed to Home Assistant as a single multi-color `light` entity supporting:
  - `Basic (0x0000)` & `Identify (0x0003)`
  - `Groups (0x0004)` & `Scenes (0x0005)`
  - `On/Off (0x0006)` (including `StartUpOnOff` and immediate ZCL attribute reporting on local button toggles)
  - `Level Control (0x0008)` (brightness, transitions, `StartUpCurrentLevel`)
  - `Color Control (0x0300)` (RGB / XY / Hue-Saturation + 2700 K–6500 K color temperature mapping and `StartUpColorTemperatureMireds`)

#### Endpoint 2 - Button Events On/Off Switch Client, `0x0000`
Implements an `On/Off (0x0006)` **client** cluster that sends a `Toggle` command to the Zigbee coordinator whenever the button is pressed. ZHA surfaces this directly as a simple stateless `zha_event` (`endpoint_id: 2`, `cluster_id: 6`, `command: "toggle"`) with no multistate handling or custom ZHA quirks required.

#### Endpoint 3 - Slow Twinkle Effect (`On/Off Output`, `0x0002`)
Exposes a native `switch` entity in ZHA via an `On/Off (0x0006)` **server** cluster (no custom ZHA quirks required).
- **Behavior:** Randomizes **LED position** and **color** (random hue at `100%` saturation) with resting brightness scaled to Endpoint 1's global `Level Control` brightness; each twinkling LED smoothly breathes down to off, swaps hue, and breathes back up.
- **Sane defaults:** `30 FPS` render loop (`33 ms`), seeded with random colors on start, triggering a **1–3 LED breathing wave every `2000 ms`** (`1600 ms` fade-down/fade-up breath duration).

#### Endpoint 4 - Rainbow Chase Effect (`On/Off Output`, `0x0002`)
Exposes a native `switch` entity in ZHA via an `On/Off (0x0006)` **server** cluster (no custom ZHA quirks required).
- **Behavior:** Continuously shifts a full rainbow gradient across all pixels at `100%` saturation, scaled by Endpoint 1's global `Level Control` brightness.
- **Sane defaults:** `30 FPS` render loop (`33 ms`), `360°` hue spread across the strip (`360° / N` pixels, e.g., `9°/pixel` at 40 LEDs), advancing at **`120°/s`** (`3 s` per full cycle).

#### Effect & Light Interaction
- Endpoint 1 acts as master power and global brightness for all modes; turning on Endpoint 3 or Endpoint 4 while Endpoint 1 is off also turns Endpoint 1 on.
- Effects are mutually exclusive: enabling one effect switch automatically turns the other off and reports the state change to ZHA. Turning both off returns the light to solid color mode.
- Both effect states (`On/Off`) are persisted for power-loss recovery (defaulting to `OFF` / solid 2700 K on initial boot).

## Firmware & Toolchain
- **SDK:** Nordic **nRF Connect SDK** (Zephyr RTOS + ZBOSS Zigbee R23 add-on), containerized via [Dockerfile](docker/Dockerfile) and [docker-compose.yml](docker-compose.yml).
- **Bootloader:** Preserves the factory Seeed Studio XIAO UF2 bootloader (`0x00000–0x27000` reserved + `0xf4000–0x100000` UF2 bootloader, configured in [boards/xiao_ble_nrf52840.overlay](boards/xiao_ble_nrf52840.overlay) alongside NVS and ZBOSS NVRAM partitions).
- **LED Driver:** Uses Zephyr's DMA-backed `worldsemi,ws2812-i2s` driver on `I2S0` (`D4` / `P0.04`, with default `i2c1` disabled) rather than CPU bit-banging so 802.15.4 / Zigbee radio timing is never disrupted.

### Building & Testing
Using `make` (recommended on Linux/WSL):
```bash
make setup                       # One-time container build + NCS/Zigbee workspace init
make test                        # Run Ztest unit tests on native_sim
make build                       # Incremental firmware build -> dist/mickey_light_<ver>.uf2
make clean-build [VERSION=x.y.z] # Pristine build (defaults to dev-YYMMDDHHmmss) -> dist/mickey_light_<ver>.uf2
make all                         # Run unit tests then build firmware
make clean                       # Remove build/, dist/, and twister-out* artifacts
```

Or directly via `docker compose`:
```bash
docker compose build
docker compose run --rm dev bash /workspace/app/docker/init-ncs.sh
docker compose run --rm dev west twister -T tests -p native_sim -v --inline-logs
docker compose run --rm dev west build --no-sysbuild -b xiao_ble/nrf52840 -p always
```

### Flashing via Factory UF2 Bootloader
> **Warning:** Before plugging a USB-C cable into the XIAO's onboard port, **disconnect power from the mounted `usb_socket`** to avoid back-feeding 5 V into your computer.

1. Build the firmware (for example `make clean-build VERSION=0.1.0` or `make clean-build`) so `dist/mickey_light_<version>.uf2` is generated (`dev-YYMMDDHHmmss` when `VERSION` is omitted).
2. Disconnect the light's external `usb_socket` power cable.
3. Connect your computer directly to the **XIAO nRF52840's onboard USB-C port**.
4. **Double-tap the tiny `RST` button** on the XIAO (next to its USB-C port). The board will mount as a USB mass-storage drive (typically named `XIAO-SENSE` or `NRF52BOOT`).
5. Drag and drop (copy) `dist/mickey_light_<version>.uf2` onto that USB drive.
6. The XIAO flashes automatically, ejects the drive, and reboots into Mickey Light firmware.
7. Unplug the XIAO USB-C cable before reconnecting power to the mounted `usb_socket`.

### Manual Hardware & ZHA Verification
1. Power the light through the mounted `usb_socket` (with the XIAO onboard USB-C unplugged) and verify it turns on in warm white (`2700 K`) without flickering.
2. Press and hold the button for **5 s** → verify the LED strip pulses blue for pairing, then adopt the device in Home Assistant ZHA (**Settings → Devices & Services → ZHA → Add Device**) and confirm it joins as a **Router**.
3. Verify the ZHA `light` entity (Endpoint 1):
   - Toggle On/Off, adjust brightness, change RGB color and Kelvin color temperature (`2700 K–6500 K`), and trigger **Identify** (white blink).
4. Verify the physical button:
   - Short press toggles the light locally, immediately updates the `light` state in ZHA, and emits a `zha_event` (`endpoint_id: 2`, `cluster_id: 6`, `command: "toggle"`).
5. Verify the effect `switch` entities (Endpoints 3 & 4):
   - **Slow Twinkle:** randomizes pixel position and color while keeping all lit pixels at the global brightness level.
   - **Rainbow Chase:** smoothly shifts the rainbow across the strip scaled by global brightness.
   - Confirm mutual exclusivity (enabling one turns the other off) and auto-power-on when enabled while the light is off.
6. Verify power-loss recovery: set a custom color/brightness (or effect), unplug `usb_socket` for a few seconds, reconnect power, and confirm the last setting is restored.
7. Press and hold the button for **10 s** → verify the red factory-reset flash sequence and confirm the device resets to `2700 K` default and leaves the Zigbee network.

## Hardware Specification
The components and connections are defined in [netlist.yaml](netlist.yaml).

![Hardware Wiring Diagram](img/wiring-diagram.png)