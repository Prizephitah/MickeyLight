#ifndef MICKEY_LIGHT_LED_EFFECTS_H_
#define MICKEY_LIGHT_LED_EFFECTS_H_

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "color_math.h"

#ifdef __cplusplus
extern "C" {
#endif

#define LED_EFFECTS_MAX_LEDS 256U

enum led_effect_mode {
	LED_EFFECT_SOLID = 0,
	LED_EFFECT_SLOW_TWINKLE,
	LED_EFFECT_RAINBOW_CHASE,
};

enum led_status_overlay {
	LED_STATUS_NONE = 0,
	LED_STATUS_PAIRING,
	LED_STATUS_FACTORY_RESET,
	LED_STATUS_IDENTIFY,
};

typedef uint32_t (*led_rng_fn)(void *user_data);

struct led_effects_config {
	uint16_t led_count;
	uint16_t twinkle_interval_ms;
	uint16_t rainbow_speed_dps;
	led_rng_fn rng_fn;
	void *rng_user_data;
};

struct led_effects_ctx {
	struct led_effects_config cfg;
	enum led_effect_mode active_mode;
	bool twinkle_seeded;
	uint32_t last_twinkle_ms;
	uint32_t rainbow_start_ms;
	uint32_t rng_state;
	uint16_t twinkle_hues[LED_EFFECTS_MAX_LEDS];
	uint16_t twinkle_next_hues[LED_EFFECTS_MAX_LEDS];
	uint32_t twinkle_breath_start_ms[LED_EFFECTS_MAX_LEDS];
	bool twinkle_breathing[LED_EFFECTS_MAX_LEDS];
};

struct led_render_params {
	bool on;
	uint8_t level;
	struct rgb8 solid_color;
	enum led_effect_mode mode;
	enum led_status_overlay status;
};

/**
 * @brief Initialize an LED effects renderer context.
 *
 * @param ctx Effects context to initialize.
 * @param cfg Configuration (LED count clamped to LED_EFFECTS_MAX_LEDS).
 */
void led_effects_init(struct led_effects_ctx *ctx, const struct led_effects_config *cfg);

/**
 * @brief Render one animation frame into an RGB pixel buffer.
 *
 * Status overlays (pairing, factory reset, identify) take visual precedence
 * without modifying saved effect/light settings.
 *
 * @param ctx        Effects context.
 * @param params     Current light state and active mode/overlay.
 * @param now_ms     Monotonic timestamp in milliseconds.
 * @param out_pixels Output RGB buffer of at least ctx->cfg.led_count elements.
 * @param out_count  Capacity of out_pixels.
 */
void led_effects_render(struct led_effects_ctx *ctx,
			const struct led_render_params *params,
			uint32_t now_ms,
			struct rgb8 *out_pixels,
			size_t out_count);

#ifdef __cplusplus
}
#endif

#endif /* MICKEY_LIGHT_LED_EFFECTS_H_ */
