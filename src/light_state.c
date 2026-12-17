#include "light_state.h"

#include <stddef.h>
#include <string.h>

static void load_factory_defaults(struct light_state_data *data)
{
	memset(data, 0, sizeof(*data));
	data->magic = LIGHT_STATE_MAGIC;
	data->version = LIGHT_STATE_VERSION;
	data->on = true;
	data->level = COLOR_ZCL_MAX_LEVEL;
	data->color_mode = LIGHT_COLOR_MODE_CT;
	data->color_temp_mireds = COLOR_MIREDS_WARM; /* 2700 K */
	data->hue = 0U;
	data->saturation = 0U;
	data->x = 29972U; /* ~2700 K reference */
	data->y = 26411U;
	data->effect = LED_EFFECT_SOLID;
}

static bool is_valid_saved_data(const struct light_state_data *data)
{
	if (data->magic != LIGHT_STATE_MAGIC || data->version != LIGHT_STATE_VERSION) {
		return false;
	}
	if (data->color_mode > LIGHT_COLOR_MODE_XY) {
		return false;
	}
	if (data->effect > LED_EFFECT_RAINBOW_CHASE) {
		return false;
	}
	return true;
}

static void commit_change(struct light_state_ctx *ctx, uint32_t flags)
{
	if (flags == 0U) {
		return;
	}
	if (ctx->ops.schedule_save != NULL) {
		ctx->ops.schedule_save(&ctx->data, ctx->ops.user_data);
	}
	if (ctx->ops.on_changed != NULL) {
		ctx->ops.on_changed(&ctx->data, flags, ctx->ops.user_data);
	}
}

void light_state_init(struct light_state_ctx *ctx, const struct light_state_ops *ops)
{
	if (ctx == NULL) {
		return;
	}

	memset(ctx, 0, sizeof(*ctx));
	if (ops != NULL) {
		ctx->ops = *ops;
	}
	ctx->status = LED_STATUS_NONE;

	struct light_state_data loaded = {0};
	if (ctx->ops.load != NULL && ctx->ops.load(&loaded, ctx->ops.user_data) && is_valid_saved_data(&loaded)) {
		ctx->data = loaded;
		if (ctx->data.level > COLOR_ZCL_MAX_LEVEL) {
			ctx->data.level = COLOR_ZCL_MAX_LEVEL;
		}
	} else {
		load_factory_defaults(&ctx->data);
	}
}

void light_state_reset_defaults(struct light_state_ctx *ctx)
{
	if (ctx == NULL) {
		return;
	}

	load_factory_defaults(&ctx->data);
	commit_change(ctx, LIGHT_CHG_ALL);
}

void light_state_toggle(struct light_state_ctx *ctx)
{
	if (ctx == NULL) {
		return;
	}

	ctx->data.on = !ctx->data.on;
	commit_change(ctx, LIGHT_CHG_ON);
}

void light_state_set_on(struct light_state_ctx *ctx, bool on)
{
	if (ctx == NULL || ctx->data.on == on) {
		return;
	}

	ctx->data.on = on;
	commit_change(ctx, LIGHT_CHG_ON);
}

void light_state_set_level(struct light_state_ctx *ctx, uint8_t level)
{
	if (ctx == NULL) {
		return;
	}

	if (level > COLOR_ZCL_MAX_LEVEL) {
		level = COLOR_ZCL_MAX_LEVEL;
	}
	if (ctx->data.level == level) {
		return;
	}

	ctx->data.level = level;
	commit_change(ctx, LIGHT_CHG_LEVEL);
}

void light_state_set_ct(struct light_state_ctx *ctx, uint16_t mireds)
{
	if (ctx == NULL) {
		return;
	}

	if (ctx->data.color_mode == LIGHT_COLOR_MODE_CT && ctx->data.color_temp_mireds == mireds) {
		return;
	}

	ctx->data.color_mode = LIGHT_COLOR_MODE_CT;
	ctx->data.color_temp_mireds = mireds;
	commit_change(ctx, LIGHT_CHG_COLOR);
}

void light_state_set_hs(struct light_state_ctx *ctx, uint8_t hue, uint8_t saturation)
{
	if (ctx == NULL) {
		return;
	}

	if (hue > COLOR_ZCL_MAX_HUE) {
		hue = COLOR_ZCL_MAX_HUE;
	}
	if (saturation > COLOR_ZCL_MAX_SAT) {
		saturation = COLOR_ZCL_MAX_SAT;
	}
	if (ctx->data.color_mode == LIGHT_COLOR_MODE_HS &&
	    ctx->data.hue == hue &&
	    ctx->data.saturation == saturation) {
		return;
	}

	ctx->data.color_mode = LIGHT_COLOR_MODE_HS;
	ctx->data.hue = hue;
	ctx->data.saturation = saturation;
	commit_change(ctx, LIGHT_CHG_COLOR);
}

void light_state_set_xy(struct light_state_ctx *ctx, uint16_t x, uint16_t y)
{
	if (ctx == NULL) {
		return;
	}

	if (ctx->data.color_mode == LIGHT_COLOR_MODE_XY &&
	    ctx->data.x == x &&
	    ctx->data.y == y) {
		return;
	}

	ctx->data.color_mode = LIGHT_COLOR_MODE_XY;
	ctx->data.x = x;
	ctx->data.y = y;
	commit_change(ctx, LIGHT_CHG_COLOR);
}

void light_state_set_effect_switch(struct light_state_ctx *ctx,
				   enum led_effect_mode effect,
				   bool enable)
{
	if (ctx == NULL) {
		return;
	}
	if (effect != LED_EFFECT_SLOW_TWINKLE && effect != LED_EFFECT_RAINBOW_CHASE) {
		return;
	}

	uint32_t flags = 0U;

	if (enable) {
		if (ctx->data.effect != effect) {
			ctx->data.effect = effect;
			flags |= LIGHT_CHG_EFFECT;
		}
		if (!ctx->data.on) {
			ctx->data.on = true;
			flags |= LIGHT_CHG_ON;
		}
	} else {
		if (ctx->data.effect == effect) {
			ctx->data.effect = LED_EFFECT_SOLID;
			flags |= LIGHT_CHG_EFFECT;
		}
	}

	commit_change(ctx, flags);
}

void light_state_set_status(struct light_state_ctx *ctx, enum led_status_overlay status)
{
	if (ctx == NULL) {
		return;
	}
	ctx->status = status;
}

void light_state_to_render_params(const struct light_state_ctx *ctx, struct led_render_params *out)
{
	if (ctx == NULL || out == NULL) {
		return;
	}

	out->on = ctx->data.on;
	out->level = ctx->data.level;
	out->mode = ctx->data.effect;
	out->status = ctx->status;

	/* Convert underlying solid color at full scale; renderer applies level */
	switch (ctx->data.color_mode) {
	case LIGHT_COLOR_MODE_HS:
		color_hs_to_rgb(ctx->data.hue, ctx->data.saturation, COLOR_ZCL_MAX_LEVEL, &out->solid_color);
		break;
	case LIGHT_COLOR_MODE_XY:
		color_xy_to_rgb(ctx->data.x, ctx->data.y, COLOR_ZCL_MAX_LEVEL, &out->solid_color);
		break;
	case LIGHT_COLOR_MODE_CT:
	default:
		color_mireds_to_rgb(ctx->data.color_temp_mireds, COLOR_ZCL_MAX_LEVEL, &out->solid_color);
		break;
	}
}
