#include <zephyr/ztest.h>

#include "zigbee_adapter.h"

ZTEST(zigbee_adapter_suite, test_on_off_routing_across_endpoints)
{
	struct light_state_ctx state;
	struct zigbee_attr_snapshot snap = {0};

	light_state_init(&state, NULL);

	/* Turn off EP1 */
	zassert_true(zigbee_adapter_handle_on_off(&state, ZB_EP_LIGHT, false));
	zigbee_adapter_build_snapshot(&state.data, &snap);
	zassert_false(snap.ep1_on);
	zassert_false(snap.ep3_twinkle_on);
	zassert_false(snap.ep4_rainbow_on);

	/* Turn on EP3 Slow Twinkle -> turns on EP1 and sets EP3=true, EP4=false */
	zassert_true(zigbee_adapter_handle_on_off(&state, ZB_EP_EFFECT_TWINKLE, true));
	zigbee_adapter_build_snapshot(&state.data, &snap);
	zassert_true(snap.ep1_on);
	zassert_true(snap.ep3_twinkle_on);
	zassert_false(snap.ep4_rainbow_on);

	/* Turn on EP4 Rainbow -> mutual exclusion turns off EP3 */
	zassert_true(zigbee_adapter_handle_on_off(&state, ZB_EP_EFFECT_RAINBOW, true));
	zigbee_adapter_build_snapshot(&state.data, &snap);
	zassert_true(snap.ep1_on);
	zassert_false(snap.ep3_twinkle_on);
	zassert_true(snap.ep4_rainbow_on);

	/* Invalid endpoint returns false */
	zassert_false(zigbee_adapter_handle_on_off(&state, ZB_EP_BUTTON, true));
	zassert_false(zigbee_adapter_handle_on_off(NULL, ZB_EP_LIGHT, true));
}

ZTEST(zigbee_adapter_suite, test_level_zero_preserves_last_brightness)
{
	struct light_state_ctx state;
	struct zigbee_attr_snapshot snap = {0};

	light_state_init(&state, NULL);
	zigbee_adapter_handle_level(&state, 180U);
	zassert_equal(state.data.level, 180U);

	/* Level 0 turns light off without erasing 180 brightness */
	zigbee_adapter_handle_level(&state, 0U);
	zigbee_adapter_build_snapshot(&state.data, &snap);
	zassert_false(snap.ep1_on);
	zassert_equal(snap.ep1_level, 180U);
}

ZTEST(zigbee_adapter_suite, test_color_attribute_updates_and_snapshot)
{
	struct light_state_ctx state;
	struct zigbee_attr_snapshot snap = {0};

	light_state_init(&state, NULL);

	/* Hue + Saturation */
	zassert_true(zigbee_adapter_handle_color_attr(&state, ZB_ADAPTER_ATTR_CURRENT_HUE, 120U));
	zassert_true(zigbee_adapter_handle_color_attr(&state, ZB_ADAPTER_ATTR_CURRENT_SAT, 240U));
	zigbee_adapter_build_snapshot(&state.data, &snap);
	zassert_equal(snap.ep1_color_mode, ZB_ADAPTER_COLOR_MODE_HS);
	zassert_equal(snap.ep1_hue, 120U);
	zassert_equal(snap.ep1_sat, 240U);

	/* XY */
	zassert_true(zigbee_adapter_handle_color_attr(&state, ZB_ADAPTER_ATTR_CURRENT_X, 41943U));
	zassert_true(zigbee_adapter_handle_color_attr(&state, ZB_ADAPTER_ATTR_CURRENT_Y, 21627U));
	zigbee_adapter_build_snapshot(&state.data, &snap);
	zassert_equal(snap.ep1_color_mode, ZB_ADAPTER_COLOR_MODE_XY);
	zassert_equal(snap.ep1_x, 41943U);
	zassert_equal(snap.ep1_y, 21627U);

	/* Color Temperature */
	zassert_true(zigbee_adapter_handle_color_attr(&state, ZB_ADAPTER_ATTR_COLOR_TEMP_MIREDS, 250U));
	zigbee_adapter_build_snapshot(&state.data, &snap);
	zassert_equal(snap.ep1_color_mode, ZB_ADAPTER_COLOR_MODE_CT);
	zassert_equal(snap.ep1_mireds, 250U);

	/* Unsupported attribute returns false */
	zassert_false(zigbee_adapter_handle_color_attr(&state, 0xFFFFU, 0U));
}

ZTEST_SUITE(zigbee_adapter_suite, NULL, NULL, NULL, NULL, NULL);
