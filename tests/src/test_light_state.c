#include <zephyr/ztest.h>
#include <string.h>

#include "light_state.h"

struct mock_store {
	bool has_data;
	struct light_state_data saved;
	uint32_t save_count;
	uint32_t change_count;
	uint32_t last_flags;
};

static bool mock_load(struct light_state_data *out, void *user_data)
{
	struct mock_store *s = (struct mock_store *)user_data;
	if (!s->has_data) {
		return false;
	}
	*out = s->saved;
	return true;
}

static void mock_save(const struct light_state_data *data, void *user_data)
{
	struct mock_store *s = (struct mock_store *)user_data;
	s->has_data = true;
	s->saved = *data;
	s->save_count++;
}

static void mock_changed(const struct light_state_data *data, uint32_t changed_flags, void *user_data)
{
	ARG_UNUSED(data);
	struct mock_store *s = (struct mock_store *)user_data;
	s->change_count++;
	s->last_flags = changed_flags;
}

static struct light_state_ops make_ops(struct mock_store *s)
{
	return (struct light_state_ops){
		.load = mock_load,
		.schedule_save = mock_save,
		.on_changed = mock_changed,
		.user_data = s,
	};
}

ZTEST(light_state_suite, test_factory_default_2700k_warm_white)
{
	struct mock_store store = {0};
	struct light_state_ops ops = make_ops(&store);
	struct light_state_ctx ctx;

	light_state_init(&ctx, &ops);

	zassert_true(ctx.data.on);
	zassert_equal(ctx.data.level, 254U);
	zassert_equal(ctx.data.color_mode, LIGHT_COLOR_MODE_CT);
	zassert_equal(ctx.data.color_temp_mireds, COLOR_MIREDS_WARM);
	zassert_equal(ctx.data.effect, LED_EFFECT_SOLID);

	struct led_render_params rp = {0};
	light_state_to_render_params(&ctx, &rp);
	zassert_true(rp.on);
	zassert_equal(rp.solid_color.r, 255U);
	zassert_equal(rp.solid_color.g, 169U);
	zassert_equal(rp.solid_color.b, 87U);
}

ZTEST(light_state_suite, test_power_loss_recovery_and_corrupt_guard)
{
	struct mock_store store = {0};
	struct light_state_ops ops = make_ops(&store);
	struct light_state_ctx ctx;

	light_state_init(&ctx, &ops);
	light_state_set_level(&ctx, 120U);
	light_state_set_hs(&ctx, 85U, 200U);
	light_state_set_effect_switch(&ctx, LED_EFFECT_SLOW_TWINKLE, true);

	/* Reboot into fresh context -> should restore saved settings */
	struct light_state_ctx rebooted;
	light_state_init(&rebooted, &ops);
	zassert_true(rebooted.data.on);
	zassert_equal(rebooted.data.level, 120U);
	zassert_equal(rebooted.data.color_mode, LIGHT_COLOR_MODE_HS);
	zassert_equal(rebooted.data.hue, 85U);
	zassert_equal(rebooted.data.saturation, 200U);
	zassert_equal(rebooted.data.effect, LED_EFFECT_SLOW_TWINKLE);

	/* Corrupt magic in storage -> safely falls back to 2700K default */
	store.saved.magic = 0xDEADBEEFU;
	light_state_init(&rebooted, &ops);
	zassert_equal(rebooted.data.color_mode, LIGHT_COLOR_MODE_CT);
	zassert_equal(rebooted.data.color_temp_mireds, COLOR_MIREDS_WARM);
	zassert_equal(rebooted.data.effect, LED_EFFECT_SOLID);
}

ZTEST(light_state_suite, test_local_toggle_preserves_last_setting)
{
	struct mock_store store = {0};
	struct light_state_ops ops = make_ops(&store);
	struct light_state_ctx ctx;

	light_state_init(&ctx, &ops);
	light_state_set_level(&ctx, 80U);
	light_state_set_xy(&ctx, 41943U, 21627U);

	light_state_toggle(&ctx);
	zassert_false(ctx.data.on);
	zassert_equal(store.last_flags, LIGHT_CHG_ON);

	light_state_toggle(&ctx);
	zassert_true(ctx.data.on);
	zassert_equal(ctx.data.level, 80U);
	zassert_equal(ctx.data.color_mode, LIGHT_COLOR_MODE_XY);
	zassert_equal(ctx.data.x, 41943U);
	zassert_equal(ctx.data.y, 21627U);
}

ZTEST(light_state_suite, test_effect_mutual_exclusivity_and_auto_on)
{
	struct mock_store store = {0};
	struct light_state_ops ops = make_ops(&store);
	struct light_state_ctx ctx;

	light_state_init(&ctx, &ops);
	light_state_set_on(&ctx, false);
	zassert_false(ctx.data.on);

	/* Enabling Slow Twinkle while off turns master power on */
	light_state_set_effect_switch(&ctx, LED_EFFECT_SLOW_TWINKLE, true);
	zassert_true(ctx.data.on);
	zassert_equal(ctx.data.effect, LED_EFFECT_SLOW_TWINKLE);
	zassert_equal(store.last_flags, (LIGHT_CHG_EFFECT | LIGHT_CHG_ON));

	/* Enabling Rainbow Chase disables Slow Twinkle */
	light_state_set_effect_switch(&ctx, LED_EFFECT_RAINBOW_CHASE, true);
	zassert_equal(ctx.data.effect, LED_EFFECT_RAINBOW_CHASE);
	zassert_equal(store.last_flags, LIGHT_CHG_EFFECT);

	/* Disabling inactive Twinkle switch is a no-op */
	uint32_t prev_changes = store.change_count;
	light_state_set_effect_switch(&ctx, LED_EFFECT_SLOW_TWINKLE, false);
	zassert_equal(store.change_count, prev_changes);
	zassert_equal(ctx.data.effect, LED_EFFECT_RAINBOW_CHASE);

	/* Disabling active Rainbow returns to Solid while keeping light ON */
	light_state_set_effect_switch(&ctx, LED_EFFECT_RAINBOW_CHASE, false);
	zassert_true(ctx.data.on);
	zassert_equal(ctx.data.effect, LED_EFFECT_SOLID);

	/* Reset restores factory defaults */
	light_state_reset_defaults(&ctx);
	zassert_equal(ctx.data.color_mode, LIGHT_COLOR_MODE_CT);
	zassert_equal(ctx.data.color_temp_mireds, COLOR_MIREDS_WARM);
	zassert_equal(ctx.data.level, 254U);
	zassert_equal(store.last_flags, LIGHT_CHG_ALL);
}

ZTEST_SUITE(light_state_suite, NULL, NULL, NULL, NULL, NULL);
