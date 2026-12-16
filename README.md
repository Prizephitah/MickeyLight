# Mickey Light

This project is about building a Zigbee smart light around the nRF52840 microcontroller. The intention is to allow it to be adopted in Home Assistant via the ZHA module.
## Functionality
The light is powered by a USB-C socket that requests 5V. When the light is connected to power it defaults to power on at a default light setting. Once paired with a Zigbee controller, the light is controllable as a multi-color light entity.

The button toggles the light on and off. When toggled on, it turns on at the last defined light setting. The button press events is made available to Home Assistant.

The light also acts as a Zigbee router.

## Specification
The components and the connections are defined in [netlist.yaml](netlist.yaml)