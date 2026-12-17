#include "led_hw.h"

#include <zephyr/device.h>
#include <zephyr/drivers/led_strip.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/random/random.h>

LOG_MODULE_REGISTER(led_hw, LOG_LEVEL_INF);

#define STRIP_NODE DT_ALIAS(led_strip)
#define FRAME_PERIOD_MS (1000U / CONFIG_MICKEYLIGHT_FPS)

static const struct device *const strip_dev = DEVICE_DT_GET(STRIP_NODE);

static struct led_effects_ctx effects_ctx;
static struct rgb8 rgb_frame[CONFIG_MICKEYLIGHT_LED_COUNT];
static struct led_rgb strip_pixels[CONFIG_MICKEYLIGHT_LED_COUNT];

static struct k_work_delayable render_work;
static led_hw_get_params_fn params_cb;
static void *params_user_data;

static uint32_t hw_rng(void *user_data)
{
	ARG_UNUSED(user_data);
	return sys_rand32_get();
}

static void render_frame(void)
{
	if (params_cb == NULL) {
		return;
	}

	struct led_render_params params = {0};
	params_cb(&params, params_user_data);

	led_effects_render(&effects_ctx,
			   &params,
			   k_uptime_get_32(),
			   rgb_frame,
			   CONFIG_MICKEYLIGHT_LED_COUNT);

	for (size_t i = 0U; i < CONFIG_MICKEYLIGHT_LED_COUNT; i++) {
		strip_pixels[i].r = rgb_frame[i].r;
		strip_pixels[i].g = rgb_frame[i].g;
		strip_pixels[i].b = rgb_frame[i].b;
	}

	int err = led_strip_update_rgb(strip_dev, strip_pixels, CONFIG_MICKEYLIGHT_LED_COUNT);
	if (err != 0) {
		LOG_ERR("led_strip_update_rgb failed (err %d)", err);
	}
}

static void render_work_handler(struct k_work *work)
{
	ARG_UNUSED(work);

	render_frame();
	(void)k_work_schedule(&render_work, K_MSEC(FRAME_PERIOD_MS));
}

int led_hw_init(led_hw_get_params_fn get_params, void *user_data)
{
	if (!device_is_ready(strip_dev)) {
		LOG_ERR("LED strip device %s not ready", strip_dev->name);
		return -ENODEV;
	}

	params_cb = get_params;
	params_user_data = user_data;

	struct led_effects_config cfg = {
		.led_count = CONFIG_MICKEYLIGHT_LED_COUNT,
		.twinkle_interval_ms = CONFIG_MICKEYLIGHT_TWINKLE_INTERVAL_MS,
		.rainbow_speed_dps = CONFIG_MICKEYLIGHT_RAINBOW_SPEED_DPS,
		.rng_fn = hw_rng,
		.rng_user_data = NULL,
	};
	led_effects_init(&effects_ctx, &cfg);

	k_work_init_delayable(&render_work, render_work_handler);
	render_frame();
	(void)k_work_schedule(&render_work, K_MSEC(FRAME_PERIOD_MS));

	LOG_INF("LED strip ready (%d pixels @ %d FPS)",
		CONFIG_MICKEYLIGHT_LED_COUNT,
		CONFIG_MICKEYLIGHT_FPS);
	return 0;
}

void led_hw_trigger_render(void)
{
	if (params_cb != NULL) {
		(void)k_work_reschedule(&render_work, K_NO_WAIT);
	}
}
