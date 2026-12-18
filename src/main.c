#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>

#include "button_hw.h"
#include "led_hw.h"
#include "light_state.h"
#include "nvs_store.h"
#include "zigbee_app.h"

#ifndef MICKEYLIGHT_VERSION_STR
#define MICKEYLIGHT_VERSION_STR "dev-unknown"
#endif

LOG_MODULE_REGISTER(mickey_light, LOG_LEVEL_INF);

static struct light_state_ctx app_state;
static struct k_mutex state_lock;
static struct k_work_delayable status_clear_work;

static void status_clear_handler(struct k_work *work)
{
	ARG_UNUSED(work);

	k_mutex_lock(&state_lock, K_FOREVER);
	light_state_set_status(&app_state, LED_STATUS_NONE);
	k_mutex_unlock(&state_lock);

	led_hw_trigger_render();
}

static void get_render_params(struct led_render_params *out, void *user_data)
{
	ARG_UNUSED(user_data);

	k_mutex_lock(&state_lock, K_FOREVER);
	light_state_to_render_params(&app_state, out);
	k_mutex_unlock(&state_lock);
}

static void on_state_changed(const struct light_state_data *data,
			     uint32_t changed_flags,
			     void *user_data)
{
	ARG_UNUSED(data);
	ARG_UNUSED(changed_flags);
	ARG_UNUSED(user_data);

	led_hw_trigger_render();
}

static void on_button_event(enum button_event evt, void *user_data)
{
	ARG_UNUSED(user_data);

	switch (evt) {
	case BUTTON_EVENT_SHORT_PRESS:
		LOG_INF("Button: short press (toggle)");
		k_mutex_lock(&state_lock, K_FOREVER);
		light_state_toggle(&app_state);
		k_mutex_unlock(&state_lock);
		zigbee_app_sync_state();
		zigbee_app_send_button_toggle();
		break;

	case BUTTON_EVENT_PAIRING:
		LOG_INF("Button: 5s hold (pairing mode)");
		k_mutex_lock(&state_lock, K_FOREVER);
		light_state_set_status(&app_state, LED_STATUS_PAIRING);
		k_mutex_unlock(&state_lock);
		led_hw_trigger_render();
		zigbee_app_start_pairing();
		(void)k_work_reschedule(&status_clear_work, K_SECONDS(180));
		break;

	case BUTTON_EVENT_FACTORY_RESET:
		LOG_WRN("Button: 10s hold (factory reset)");
		(void)nvs_store_erase();
		k_mutex_lock(&state_lock, K_FOREVER);
		light_state_reset_defaults(&app_state);
		light_state_set_status(&app_state, LED_STATUS_FACTORY_RESET);
		k_mutex_unlock(&state_lock);
		led_hw_trigger_render();
		zigbee_app_sync_state();
		zigbee_app_factory_reset();
		(void)k_work_reschedule(&status_clear_work, K_SECONDS(2));
		break;

	case BUTTON_EVENT_NONE:
	default:
		break;
	}
}

int main(void)
{
	LOG_INF("Mickey Light %s starting (LEDs=%d)",
		MICKEYLIGHT_VERSION_STR, CONFIG_MICKEYLIGHT_LED_COUNT);

	k_mutex_init(&state_lock);
	k_work_init_delayable(&status_clear_work, status_clear_handler);

	int err = nvs_store_init();
	if (err != 0) {
		LOG_ERR("Settings init failed (%d); continuing with defaults", err);
	}

	struct light_state_ops ops = {
		.load = nvs_store_load,
		.schedule_save = nvs_store_schedule_save,
		.on_changed = on_state_changed,
		.user_data = NULL,
	};

	k_mutex_lock(&state_lock, K_FOREVER);
	light_state_init(&app_state, &ops);
	k_mutex_unlock(&state_lock);

	err = led_hw_init(get_render_params, NULL);
	if (err != 0) {
		LOG_ERR("LED hardware init failed (%d)", err);
		return err;
	}

	err = button_hw_init(on_button_event, NULL);
	if (err != 0) {
		LOG_ERR("Button hardware init failed (%d)", err);
		return err;
	}

	err = zigbee_app_init(&app_state, &state_lock);
	if (err != 0) {
		LOG_ERR("Zigbee init failed (%d)", err);
		return err;
	}

	return 0;
}
