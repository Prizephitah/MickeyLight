# Mickey Light

This project is about building a Zigbee smart light around the Seeed Studio XIAO nRF52840 microcontroller, designed to be adopted in Home Assistant via the ZHA integration.

## Functionality

### Power & Startup Behavior
- The light is powered via a mounted USB-C socket (`usb_socket`) requesting 5 V (via 5.1 kΩ `Rd` pull-downs on CC1/CC2; 4.7 kΩ with 1% tolerance is fine if 5.1 kΩ is unavailable).
- **Power Warning:** Never supply power to the mounted `usb_socket` and the XIAO's onboard USB-C port at the same time. The XIAO's `5V` pin is wired directly to its onboard USB-C `VBUS` without a blocking diode, so powering both simultaneously will back-feed 5 V into the host/charger.
- **Power Budget:** The exact WS2812B LED count is not finalized yet (provisional: 40 pixels in [netlist.yaml](netlist.yaml)). The required 5 V PSU current rating will be specified once the final LED count is confirmed (budget ~60 mA per pixel at full white, plus ~100 mA for the MCU/radio).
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

## Firmware & Toolchain
- **SDK:** Nordic **nRF Connect SDK** (Zephyr RTOS + ZBOSS Zigbee stack) via VS Code (`xiao_ble/nrf52840` target).
- **Bootloader:** Preserve the XIAO UF2 bootloader flash layout (`0x27000` app offset via `pm_static`) if UF2 drag-and-drop flashing is used.
- **LED Driver:** Use a DMA-backed Zephyr `ws2812` driver (e.g., `I2S`, `SPI`, or `PWM+EasyDMA` on `D4` / `P0.04`) rather than CPU bit-banging so 802.15.4 / Zigbee radio timing is never disrupted.

## Hardware Specification
The components and connections are defined in [netlist.yaml](netlist.yaml).