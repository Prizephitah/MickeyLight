#include "led_effects.h"

#include <string.h>

#define DEFAULT_TWINKLE_INTERVAL_MS 250U
#define DEFAULT_RAINBOW_SPEED_DPS   30U
#define FULL_SAT_PCT                100U

static uint32_t next_random(struct led_effects_ctx *ctx)
{
	if (ctx->cfg.rng_fn != NULL) {
		return ctx->cfg.rng_fn(ctx->cfg.rng_user_data);
	}

	/* Fallback xorshift32 PRNG when no external RNG callback is supplied */
	uint32_t x = ctx->rng_state;
	if (x == 0U) {
		x = 0xA341316CU;
	}
	x ^= x << 13;
	x ^= x >> 17;
	x ^= x << 5;
	ctx->rng_state = x;
	return x;
}

static void fill_solid(struct rgb8 *out_pixels, size_t count, struct rgb8 color)
{
	for (size_t i = 0U; i < count; i++) {
		out_pixels[i] = color;
	}
}

static void render_status_overlay(enum led_status_overlay status,
				  uint32_t now_ms,
				  struct rgb8 *out_pixels,
				  size_t count)
{
	switch (status) {
	case LED_STATUS_PAIRING: {
		/* 2000 ms smooth gamma-curved blue breathe (1000 ms up, 1000 ms down) */
		uint32_t phase = now_ms % 2000U;
		uint32_t ramp = (phase < 1000U) ? phase : (2000U - phase);
		uint32_t curved = (ramp * ramp * 251U + 500000U) / 1000000U;
		uint8_t blue = (uint8_t)(4U + curved);
		fill_solid(out_pixels, count, (struct rgb8){0U, 0U, blue});
		break;
	}
	case LED_STATUS_FACTORY_RESET: {
		/* Fast 200 ms red blink */
		bool on_phase = ((now_ms / 100U) % 2U) == 0U;
		struct rgb8 color = on_phase ? (struct rgb8){255U, 0U, 0U} : (struct rgb8){0U, 0U, 0U};
		fill_solid(out_pixels, count, color);
		break;
	}
	case LED_STATUS_IDENTIFY: {
		/* 1000 ms white identify blink (500 ms on / 500 ms off) */
		bool on_phase = ((now_ms / 500U) % 2U) == 0U;
		struct rgb8 color = on_phase ? (struct rgb8){255U, 255U, 255U} : (struct rgb8){0U, 0U, 0U};
		fill_solid(out_pixels, count, color);
		break;
	}
	case LED_STATUS_NONE:
	default:
		break;
	}
}

static void seed_twinkle(struct led_effects_ctx *ctx, size_t count, uint32_t now_ms)
{
	for (size_t i = 0U; i < count; i++) {
		ctx->twinkle_hues[i] = (uint16_t)(next_random(ctx) % 360U);
	}
	ctx->twinkle_seeded = true;
	ctx->last_twinkle_ms = now_ms;
}

static void render_twinkle(struct led_effects_ctx *ctx,
			   uint8_t level,
			   uint32_t now_ms,
			   struct rgb8 *out_pixels,
			   size_t count)
{
	if (!ctx->twinkle_seeded) {
		seed_twinkle(ctx, count, now_ms);
	} else {
		uint32_t elapsed = now_ms - ctx->last_twinkle_ms;
		uint32_t interval = ctx->cfg.twinkle_interval_ms;
		if (elapsed >= interval) {
			uint32_t steps = elapsed / interval;
			/* Cap catch-up steps in case of long pauses */
			if (steps > count) {
				steps = count;
			}
			for (uint32_t s = 0U; s < steps; s++) {
				size_t idx = (size_t)(next_random(ctx) % count);
				ctx->twinkle_hues[idx] = (uint16_t)(next_random(ctx) % 360U);
			}
			ctx->last_twinkle_ms += (elapsed / interval) * interval;
		}
	}

	/* Fixed global brightness: only LED position and hue are randomized */
	for (size_t i = 0U; i < count; i++) {
		color_hsv_deg_to_rgb(ctx->twinkle_hues[i], FULL_SAT_PCT, level, &out_pixels[i]);
	}
}

static void render_rainbow(struct led_effects_ctx *ctx,
			   uint8_t level,
			   uint32_t now_ms,
			   struct rgb8 *out_pixels,
			   size_t count)
{
	uint32_t elapsed_ms = now_ms - ctx->rainbow_start_ms;
	uint32_t phase_deg = ((elapsed_ms * (uint32_t)ctx->cfg.rainbow_speed_dps) / 1000U) % 360U;

	for (size_t i = 0U; i < count; i++) {
		uint16_t pixel_offset = (uint16_t)(((uint32_t)i * 360U) / count);
		uint16_t hue = (uint16_t)((phase_deg + pixel_offset) % 360U);
		color_hsv_deg_to_rgb(hue, FULL_SAT_PCT, level, &out_pixels[i]);
	}
}

void led_effects_init(struct led_effects_ctx *ctx, const struct led_effects_config *cfg)
{
	if (ctx == NULL) {
		return;
	}

	memset(ctx, 0, sizeof(*ctx));
	if (cfg != NULL) {
		ctx->cfg = *cfg;
	}

	if (ctx->cfg.led_count > LED_EFFECTS_MAX_LEDS) {
		ctx->cfg.led_count = LED_EFFECTS_MAX_LEDS;
	}
	if (ctx->cfg.twinkle_interval_ms == 0U) {
		ctx->cfg.twinkle_interval_ms = DEFAULT_TWINKLE_INTERVAL_MS;
	}
	if (ctx->cfg.rainbow_speed_dps == 0U) {
		ctx->cfg.rainbow_speed_dps = DEFAULT_RAINBOW_SPEED_DPS;
	}
	ctx->rng_state = 0x6D2B79F5U;
}

void led_effects_render(struct led_effects_ctx *ctx,
			const struct led_render_params *params,
			uint32_t now_ms,
			struct rgb8 *out_pixels,
			size_t out_count)
{
	if (ctx == NULL || params == NULL || out_pixels == NULL || out_count == 0U || ctx->cfg.led_count == 0U) {
		return;
	}

	size_t count = (out_count < ctx->cfg.led_count) ? out_count : ctx->cfg.led_count;

	if (params->status != LED_STATUS_NONE) {
		render_status_overlay(params->status, now_ms, out_pixels, count);
		return;
	}

	if (!params->on || params->level == 0U) {
		fill_solid(out_pixels, count, (struct rgb8){0U, 0U, 0U});
		return;
	}

	if (params->mode != ctx->active_mode) {
		ctx->active_mode = params->mode;
		if (params->mode == LED_EFFECT_SLOW_TWINKLE) {
			ctx->twinkle_seeded = false;
		} else if (params->mode == LED_EFFECT_RAINBOW_CHASE) {
			ctx->rainbow_start_ms = now_ms;
		}
	}

	switch (params->mode) {
	case LED_EFFECT_SLOW_TWINKLE:
		render_twinkle(ctx, params->level, now_ms, out_pixels, count);
		break;
	case LED_EFFECT_RAINBOW_CHASE:
		render_rainbow(ctx, params->level, now_ms, out_pixels, count);
		break;
	case LED_EFFECT_SOLID:
	default: {
		struct rgb8 scaled = {0};
		color_scale_rgb(&params->solid_color, params->level, &scaled);
		fill_solid(out_pixels, count, scaled);
		break;
	}
	}
}
