#ifndef MICKEY_LIGHT_STATE_H_
#define MICKEY_LIGHT_STATE_H_

#include <stdbool.h>
#include <stdint.h>

#include "color_math.h"
#include "led_effects.h"

#ifdef __cplusplus
extern "C" {
#endif

#define LIGHT_STATE_MAGIC   0x4D4C5354U /* "MLST" ie. Mickey Light STate */
#define LIGHT_STATE_VERSION 1U

#define LIGHT_CHG_ON     (1U << 0)
#define LIGHT_CHG_LEVEL  (1U << 1)
#define LIGHT_CHG_COLOR  (1U << 2)
#define LIGHT_CHG_EFFECT (1U << 3)
#define LIGHT_CHG_ALL    (LIGHT_CHG_ON | LIGHT_CHG_LEVEL | LIGHT_CHG_COLOR | LIGHT_CHG_EFFECT)

enum light_color_mode {
	LIGHT_COLOR_MODE_CT = 0,
	LIGHT_COLOR_MODE_HS,
	LIGHT_COLOR_MODE_XY,
};

struct light_state_data {
	uint32_t magic;
	uint16_t version;
	bool on;
	uint8_t level;
	enum light_color_mode color_mode;
	uint16_t color_temp_mireds;
	uint8_t hue;
	uint8_t saturation;
	uint16_t x;
	uint16_t y;
	enum led_effect_mode effect;
};

struct light_state_ops {
	bool (*load)(struct light_state_data *out, void *user_data);
	void (*schedule_save)(const struct light_state_data *data, void *user_data);
	void (*on_changed)(const struct light_state_data *data, uint32_t changed_flags, void *user_data);
	void *user_data;
};

struct light_state_ctx {
	struct light_state_data data;
	struct light_state_ops ops;
	enum led_status_overlay status;
};

/**
 * @brief Initialize light state, restoring saved state or 2700K warm-white default.
 *
 * @param ctx Light state context.
 * @param ops Optional persistence and change-notification callbacks.
 */
void light_state_init(struct light_state_ctx *ctx, const struct light_state_ops *ops);

/**
 * @brief Reset light state to factory defaults (ON, 2700K, full level, solid mode).
 */
void light_state_reset_defaults(struct light_state_ctx *ctx);

/**
 * @brief Toggle master light on/off while preserving the last defined settings.
 */
void light_state_toggle(struct light_state_ctx *ctx);

void light_state_set_on(struct light_state_ctx *ctx, bool on);
void light_state_set_level(struct light_state_ctx *ctx, uint8_t level);
void light_state_set_ct(struct light_state_ctx *ctx, uint16_t mireds);
void light_state_set_hs(struct light_state_ctx *ctx, uint8_t hue, uint8_t saturation);
void light_state_set_xy(struct light_state_ctx *ctx, uint16_t x, uint16_t y);

/**
 * @brief Set an effect switch (EP3 Slow Twinkle or EP4 Rainbow Chase).
 *
 * Enforces mutual exclusivity between effects and automatically turns master
 * power on if an effect is enabled while the light is off.
 *
 * @param ctx    Light state context.
 * @param effect Effect corresponding to the switch (TWINKLE or RAINBOW).
 * @param enable True to turn this effect switch on, false to turn it off.
 */
void light_state_set_effect_switch(struct light_state_ctx *ctx,
				   enum led_effect_mode effect,
				   bool enable);

/**
 * @brief Set temporary visual status overlay (pairing, factory reset, identify).
 */
void light_state_set_status(struct light_state_ctx *ctx, enum led_status_overlay status);

/**
 * @brief Convert current light state into renderer parameters for led_effects_render().
 */
void light_state_to_render_params(const struct light_state_ctx *ctx, struct led_render_params *out);

#ifdef __cplusplus
}
#endif

#endif /* MICKEY_LIGHT_STATE_H_ */
