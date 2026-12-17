#ifndef MICKEY_LIGHT_ZIGBEE_ADAPTER_H_
#define MICKEY_LIGHT_ZIGBEE_ADAPTER_H_

#include <stdbool.h>
#include <stdint.h>

#include "light_state.h"

#ifdef __cplusplus
extern "C" {
#endif

#define ZB_EP_LIGHT          1U
#define ZB_EP_BUTTON         2U
#define ZB_EP_EFFECT_TWINKLE 3U
#define ZB_EP_EFFECT_RAINBOW 4U

/* Subset of ZCL Color Control attribute IDs used by Mickey Light */
#define ZB_ADAPTER_ATTR_CURRENT_HUE        0x0000U
#define ZB_ADAPTER_ATTR_CURRENT_SAT        0x0001U
#define ZB_ADAPTER_ATTR_CURRENT_X          0x0003U
#define ZB_ADAPTER_ATTR_CURRENT_Y          0x0004U
#define ZB_ADAPTER_ATTR_COLOR_TEMP_MIREDS  0x0007U

/* ZCL ColorMode values */
#define ZB_ADAPTER_COLOR_MODE_HS 0x00U
#define ZB_ADAPTER_COLOR_MODE_XY 0x01U
#define ZB_ADAPTER_COLOR_MODE_CT 0x02U

struct zigbee_attr_snapshot {
	bool ep1_on;
	uint8_t ep1_level;
	uint8_t ep1_hue;
	uint8_t ep1_sat;
	uint16_t ep1_x;
	uint16_t ep1_y;
	uint16_t ep1_mireds;
	uint8_t ep1_color_mode;
	bool ep3_twinkle_on;
	bool ep4_rainbow_on;
};

/**
 * @brief Handle an incoming ZCL On/Off attribute write for EP1, EP3, or EP4.
 *
 * @param state Light state context.
 * @param ep    Destination Zigbee endpoint (1, 3, or 4).
 * @param on    New On/Off boolean value.
 * @return true if endpoint was handled, false otherwise.
 */
bool zigbee_adapter_handle_on_off(struct light_state_ctx *state, uint8_t ep, bool on);

/**
 * @brief Handle an incoming ZCL Level Control update on EP1.
 *
 * Preserves the last non-zero brightness when ZCL sends level=0 so toggling
 * back on restores a visible brightness.
 *
 * @param state Light state context.
 * @param level New ZCL level (0..254).
 */
void zigbee_adapter_handle_level(struct light_state_ctx *state, uint8_t level);

/**
 * @brief Handle an incoming ZCL Color Control attribute write on EP1.
 *
 * @param state   Light state context.
 * @param attr_id ZCL Color Control attribute ID.
 * @param value16 Raw 16-bit (or zero-extended 8-bit) attribute value.
 * @return true if attribute was handled, false if unsupported.
 */
bool zigbee_adapter_handle_color_attr(struct light_state_ctx *state,
				      uint16_t attr_id,
				      uint16_t value16);

/**
 * @brief Compute ZCL attribute snapshot for EP1, EP3, and EP4 from light_state.
 */
void zigbee_adapter_build_snapshot(const struct light_state_data *data,
				   struct zigbee_attr_snapshot *out);

#ifdef __cplusplus
}
#endif

#endif /* MICKEY_LIGHT_ZIGBEE_ADAPTER_H_ */
