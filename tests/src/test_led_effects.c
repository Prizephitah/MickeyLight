#include <zephyr/ztest.h>
#include <string.h>

#include "led_effects.h"

static uint32_t mock_rng_counter;

static uint32_t mock_rng(void *user_data)
{
	ARG_UNUSED(user_data);
	/* Deterministic sequence exercising distinct pixel indices and hues */
	mock_rng_counter = mock_rng_counter * 1664525U + 1013904223U;
	return mock_rng_counter;
}

static uint8_t max_channel(const struct rgb8 *c)
{
	uint8_t m = c->r;
	if (c->g > m) {
		m = c->g;
	}
	if (c->b > m) {
		m = c->b;
	}
	return m;
}

static struct led_effects_ctx make_ctx(uint16_t count)
{
	struct led_effects_ctx ctx;
	mock_rng_counter = 12345U;
	struct led_effects_config cfg = {
		.led_count = count,
		.twinkle_interval_ms = 2000U,
		.rainbow_speed_dps = 120U,
		.rng_fn = mock_rng,
		.rng_user_data = NULL,
	};
	led_effects_init(&ctx, &cfg);
	return ctx;
}

ZTEST(led_effects_suite, test_solid_on_off_and_scaling)
{
	struct led_effects_ctx ctx = make_ctx(40U);
	struct rgb8 buf[40] = {0};

	struct led_render_params params = {
		.on = true,
		.level = 127U,
		.solid_color = {255U, 100U, 50U},
		.mode = LED_EFFECT_SOLID,
		.status = LED_STATUS_NONE,
	};

	led_effects_render(&ctx, &params, 0U, buf, 40U);
	for (size_t i = 0U; i < 40U; i++) {
		zassert_within(buf[i].r, 128U, 1U);
		zassert_within(buf[i].g, 50U, 1U);
		zassert_within(buf[i].b, 25U, 1U);
	}

	params.on = false;
	led_effects_render(&ctx, &params, 33U, buf, 40U);
	for (size_t i = 0U; i < 40U; i++) {
		zassert_equal(buf[i].r, 0U);
		zassert_equal(buf[i].g, 0U);
		zassert_equal(buf[i].b, 0U);
	}
}

ZTEST(led_effects_suite, test_twinkle_breathing_wave_and_2s_cadence)
{
	struct led_effects_ctx ctx = make_ctx(40U);
	struct rgb8 frame0[40] = {0};
	struct rgb8 frame1[40] = {0};
	struct rgb8 frame_start[40] = {0};
	struct rgb8 frame_mid[40] = {0};
	struct rgb8 frame_trough[40] = {0};
	struct rgb8 frame_done[40] = {0};

	struct led_render_params params = {
		.on = true,
		.level = 127U,
		.mode = LED_EFFECT_SLOW_TWINKLE,
		.status = LED_STATUS_NONE,
	};

	/* Initial render seeds all 40 pixels; resting brightness matches level=127 (~128) */
	led_effects_render(&ctx, &params, 0U, frame0, 40U);
	for (size_t i = 0U; i < 40U; i++) {
		zassert_within(max_channel(&frame0[i]), 128U, 1U, "Resting brightness must match level");
	}

	/* Before 2000 ms (e.g. 1900 ms), no pixel should change */
	led_effects_render(&ctx, &params, 1900U, frame1, 40U);
	zassert_mem_equal(frame0, frame1, sizeof(frame0), "No twinkle wave before 2000 ms");

	/* At 2000 ms, a wave of 1-3 pixels starts breathing without an abrupt snap */
	led_effects_render(&ctx, &params, 2000U, frame_start, 40U);
	int breathing_count = 0;
	for (size_t i = 0U; i < 40U; i++) {
		if (ctx.twinkle_breathing[i]) {
			breathing_count++;
		}
	}
	zassert_true(breathing_count >= 1 && breathing_count <= 3,
		     "Expected 1-3 pixels breathing per 2000 ms wave");
	zassert_mem_equal(frame0, frame_start, sizeof(frame0),
			  "Breath must start smoothly from current color without snapping");

	/* Halfway down (2400 ms = +400 ms), breathing pixels dim smoothly while others stay steady */
	led_effects_render(&ctx, &params, 2400U, frame_mid, 40U);
	for (size_t i = 0U; i < 40U; i++) {
		if (ctx.twinkle_breathing[i]) {
			zassert_true(max_channel(&frame_mid[i]) > 0U && max_channel(&frame_mid[i]) < 120U,
				     "Breathing pixel should dim smoothly mid-fade");
		} else {
			zassert_within(max_channel(&frame_mid[i]), 128U, 1U);
		}
	}

	/* At trough (2800 ms = +800 ms), breathing pixels reach 0 before switching hue */
	led_effects_render(&ctx, &params, 2800U, frame_trough, 40U);
	for (size_t i = 0U; i < 40U; i++) {
		if (ctx.twinkle_breathing[i]) {
			zassert_equal(max_channel(&frame_trough[i]), 0U,
				      "Breathing pixel should reach 0 at trough");
		}
	}

	/* At completion (3600 ms = +1600 ms), breathing finishes back at global brightness */
	led_effects_render(&ctx, &params, 3600U, frame_done, 40U);
	for (size_t i = 0U; i < 40U; i++) {
		zassert_false(ctx.twinkle_breathing[i], "Breath should complete after 1600 ms");
		zassert_within(max_channel(&frame_done[i]), 128U, 1U);
	}

	/* Changing global brightness scales all pixels uniformly */
	params.level = 254U;
	led_effects_render(&ctx, &params, 3650U, frame_done, 40U);
	for (size_t i = 0U; i < 40U; i++) {
		zassert_equal(max_channel(&frame_done[i]), 255U);
	}
}

ZTEST(led_effects_suite, test_rainbow_chase_spread_and_speed)
{
	struct led_effects_ctx ctx = make_ctx(40U);
	struct rgb8 buf[40] = {0};

	struct led_render_params params = {
		.on = true,
		.level = 254U,
		.mode = LED_EFFECT_RAINBOW_CHASE,
		.status = LED_STATUS_NONE,
	};

	/* t = 0 ms: pixel 0 is 0 deg (Red), pixel 20 is 180 deg (Cyan) */
	led_effects_render(&ctx, &params, 0U, buf, 40U);
	zassert_equal(buf[0].r, 255U);
	zassert_equal(buf[0].g, 0U);
	zassert_equal(buf[0].b, 0U);

	zassert_equal(buf[20].r, 0U);
	zassert_equal(buf[20].g, 255U);
	zassert_equal(buf[20].b, 255U);

	/* t = 1000 ms at 120 deg/s -> +120 deg -> pixel 0 is Green */
	led_effects_render(&ctx, &params, 1000U, buf, 40U);
	zassert_equal(buf[0].r, 0U);
	zassert_equal(buf[0].g, 255U);
	zassert_equal(buf[0].b, 0U);

	/* t = 3000 ms -> +360 deg wraps back to Red */
	led_effects_render(&ctx, &params, 3000U, buf, 40U);
	zassert_equal(buf[0].r, 255U);
	zassert_equal(buf[0].g, 0U);
	zassert_equal(buf[0].b, 0U);
}

ZTEST(led_effects_suite, test_status_overlays_and_bounds)
{
	struct led_effects_ctx ctx = make_ctx(40U);
	struct rgb8 buf[40] = {0};

	struct led_render_params params = {
		.on = false,
		.level = 100U,
		.solid_color = {255U, 200U, 100U},
		.mode = LED_EFFECT_SOLID,
		.status = LED_STATUS_PAIRING,
	};

	/* Pairing breathes smoothly over a 2000 ms gamma-curved cycle even when light is off */
	led_effects_render(&ctx, &params, 0U, buf, 40U);
	zassert_equal(buf[0].r, 0U);
	zassert_equal(buf[0].g, 0U);
	zassert_equal(buf[0].b, 4U);

	led_effects_render(&ctx, &params, 500U, buf, 40U);
	zassert_equal(buf[0].r, 0U);
	zassert_equal(buf[0].g, 0U);
	zassert_equal(buf[0].b, 67U);

	led_effects_render(&ctx, &params, 1000U, buf, 40U);
	zassert_equal(buf[0].r, 0U);
	zassert_equal(buf[0].g, 0U);
	zassert_equal(buf[0].b, 255U);

	led_effects_render(&ctx, &params, 1500U, buf, 40U);
	zassert_equal(buf[0].b, 67U);

	/* Factory reset flashes red */
	params.status = LED_STATUS_FACTORY_RESET;
	led_effects_render(&ctx, &params, 0U, buf, 40U);
	zassert_equal(buf[0].r, 255U);
	zassert_equal(buf[0].g, 0U);
	zassert_equal(buf[0].b, 0U);

	led_effects_render(&ctx, &params, 100U, buf, 40U);
	zassert_equal(buf[0].r, 0U);

	/* Identify blinks white */
	params.status = LED_STATUS_IDENTIFY;
	led_effects_render(&ctx, &params, 0U, buf, 40U);
	zassert_equal(buf[0].r, 255U);
	zassert_equal(buf[0].g, 255U);
	zassert_equal(buf[0].b, 255U);

	/* Returning to NONE restores underlying off state */
	params.status = LED_STATUS_NONE;
	led_effects_render(&ctx, &params, 600U, buf, 40U);
	zassert_equal(buf[0].r, 0U);
	zassert_equal(buf[0].g, 0U);
	zassert_equal(buf[0].b, 0U);

	/* 1-pixel and NULL safety */
	struct led_effects_ctx tiny = make_ctx(1U);
	struct rgb8 one = {0};
	params.on = true;
	params.level = 254U;
	params.mode = LED_EFFECT_RAINBOW_CHASE;
	led_effects_render(&tiny, &params, 0U, &one, 1U);
	zassert_equal(one.r, 255U);
	led_effects_render(NULL, &params, 0U, &one, 1U);
	led_effects_render(&tiny, &params, 0U, NULL, 1U);
	led_effects_render(&tiny, &params, 0U, &one, 0U);
}

ZTEST_SUITE(led_effects_suite, NULL, NULL, NULL, NULL, NULL);
