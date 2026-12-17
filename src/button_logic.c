#include "button_logic.h"

#include <stddef.h>
#include <string.h>

void button_logic_init(struct button_logic_ctx *ctx, const struct button_logic_config *cfg)
{
	if (ctx == NULL) {
		return;
	}

	memset(ctx, 0, sizeof(*ctx));
	if (cfg != NULL) {
		ctx->cfg = *cfg;
	}

	if (ctx->cfg.debounce_ms == 0U) {
		ctx->cfg.debounce_ms = BUTTON_DEFAULT_DEBOUNCE_MS;
	}
	if (ctx->cfg.pairing_hold_ms == 0U) {
		ctx->cfg.pairing_hold_ms = BUTTON_DEFAULT_PAIRING_HOLD_MS;
	}
	if (ctx->cfg.reset_hold_ms == 0U) {
		ctx->cfg.reset_hold_ms = BUTTON_DEFAULT_RESET_HOLD_MS;
	}
	if (ctx->cfg.reset_hold_ms <= ctx->cfg.pairing_hold_ms) {
		ctx->cfg.reset_hold_ms = ctx->cfg.pairing_hold_ms + 1000U;
	}
}

enum button_event button_logic_update(struct button_logic_ctx *ctx, bool pressed, uint32_t now_ms)
{
	if (ctx == NULL) {
		return BUTTON_EVENT_NONE;
	}

	if (pressed != ctx->raw_pressed) {
		ctx->raw_pressed = pressed;
		ctx->last_raw_change_ms = now_ms;
	}

	if (ctx->raw_pressed != ctx->debounced_pressed &&
	    (now_ms - ctx->last_raw_change_ms) >= ctx->cfg.debounce_ms) {
		ctx->debounced_pressed = ctx->raw_pressed;

		if (ctx->debounced_pressed) {
			ctx->press_start_ms = now_ms;
			ctx->pairing_fired = false;
			ctx->reset_fired = false;
			return BUTTON_EVENT_NONE;
		} else {
			if (!ctx->pairing_fired && !ctx->reset_fired) {
				return BUTTON_EVENT_SHORT_PRESS;
			}
			return BUTTON_EVENT_NONE;
		}
	}

	if (ctx->debounced_pressed) {
		uint32_t held_ms = now_ms - ctx->press_start_ms;

		if (!ctx->reset_fired && held_ms >= ctx->cfg.reset_hold_ms) {
			ctx->pairing_fired = true;
			ctx->reset_fired = true;
			return BUTTON_EVENT_FACTORY_RESET;
		}

		if (!ctx->pairing_fired && held_ms >= ctx->cfg.pairing_hold_ms) {
			ctx->pairing_fired = true;
			return BUTTON_EVENT_PAIRING;
		}
	}

	return BUTTON_EVENT_NONE;
}

bool button_logic_is_pressed(const struct button_logic_ctx *ctx)
{
	if (ctx == NULL) {
		return false;
	}
	return ctx->debounced_pressed;
}
