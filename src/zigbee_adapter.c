#include "zigbee_adapter.h"

#include <stddef.h>

bool zigbee_adapter_handle_on_off(struct light_state_ctx *state, uint8_t ep, bool on)
{
	if (state == NULL) {
		return false;
	}

	switch (ep) {
	case ZB_EP_LIGHT:
		light_state_set_on(state, on);
		return true;
	case ZB_EP_EFFECT_TWINKLE:
		light_state_set_effect_switch(state, LED_EFFECT_SLOW_TWINKLE, on);
		return true;
	case ZB_EP_EFFECT_RAINBOW:
		light_state_set_effect_switch(state, LED_EFFECT_RAINBOW_CHASE, on);
		return true;
	default:
		return false;
	}
}

void zigbee_adapter_handle_level(struct light_state_ctx *state, uint8_t level)
{
	if (state == NULL) {
		return;
	}

	if (level == 0U) {
		light_state_set_on(state, false);
		return;
	}

	light_state_set_level(state, level);
}

bool zigbee_adapter_handle_color_attr(struct light_state_ctx *state,
				      uint16_t attr_id,
				      uint16_t value16)
{
	if (state == NULL) {
		return false;
	}

	switch (attr_id) {
	case ZB_ADAPTER_ATTR_CURRENT_HUE:
		light_state_set_hs(state, (uint8_t)(value16 & 0xFFU), state->data.saturation);
		return true;
	case ZB_ADAPTER_ATTR_CURRENT_SAT:
		light_state_set_hs(state, state->data.hue, (uint8_t)(value16 & 0xFFU));
		return true;
	case ZB_ADAPTER_ATTR_CURRENT_X:
		light_state_set_xy(state, value16, state->data.y);
		return true;
	case ZB_ADAPTER_ATTR_CURRENT_Y:
		light_state_set_xy(state, state->data.x, value16);
		return true;
	case ZB_ADAPTER_ATTR_COLOR_TEMP_MIREDS:
		light_state_set_ct(state, value16);
		return true;
	default:
		return false;
	}
}

void zigbee_adapter_build_snapshot(const struct light_state_data *data,
				   struct zigbee_attr_snapshot *out)
{
	if (data == NULL || out == NULL) {
		return;
	}

	out->ep1_on = data->on;
	out->ep1_level = data->level;
	out->ep1_hue = data->hue;
	out->ep1_sat = data->saturation;
	out->ep1_x = data->x;
	out->ep1_y = data->y;
	out->ep1_mireds = data->color_temp_mireds;

	switch (data->color_mode) {
	case LIGHT_COLOR_MODE_HS:
		out->ep1_color_mode = ZB_ADAPTER_COLOR_MODE_HS;
		break;
	case LIGHT_COLOR_MODE_XY:
		out->ep1_color_mode = ZB_ADAPTER_COLOR_MODE_XY;
		break;
	case LIGHT_COLOR_MODE_CT:
	default:
		out->ep1_color_mode = ZB_ADAPTER_COLOR_MODE_CT;
		break;
	}

	out->ep3_twinkle_on = (data->effect == LED_EFFECT_SLOW_TWINKLE);
	out->ep4_rainbow_on = (data->effect == LED_EFFECT_RAINBOW_CHASE);
}
