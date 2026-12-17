#include "nvs_store.h"

#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/settings/settings.h>

LOG_MODULE_REGISTER(nvs_store, LOG_LEVEL_INF);

#define SETTINGS_KEY_STATE "mickeylight/state"
#define SAVE_DEBOUNCE_MS   1000

static struct k_work_delayable save_work;
static struct k_mutex store_lock;
static struct light_state_data pending_data;

static void save_work_handler(struct k_work *work)
{
	ARG_UNUSED(work);

	struct light_state_data copy;

	k_mutex_lock(&store_lock, K_FOREVER);
	copy = pending_data;
	k_mutex_unlock(&store_lock);

	int err = settings_save_one(SETTINGS_KEY_STATE, &copy, sizeof(copy));
	if (err != 0) {
		LOG_ERR("Failed to save state (err %d)", err);
	} else {
		LOG_DBG("Saved light state to NVS");
	}
}

int nvs_store_init(void)
{
	k_mutex_init(&store_lock);
	k_work_init_delayable(&save_work, save_work_handler);

	int err = settings_subsys_init();
	if (err != 0) {
		LOG_ERR("settings_subsys_init failed (err %d)", err);
		return err;
	}

	return 0;
}

bool nvs_store_load(struct light_state_data *out, void *user_data)
{
	ARG_UNUSED(user_data);
	if (out == NULL) {
		return false;
	}

	ssize_t rc = settings_load_one(SETTINGS_KEY_STATE, out, sizeof(*out));
	if (rc == (ssize_t)sizeof(*out)) {
		LOG_INF("Loaded saved light state from NVS");
		return true;
	}

	if (rc < 0 && rc != -ENOENT) {
		LOG_WRN("Failed to load light state (rc %zd)", rc);
	}
	return false;
}

void nvs_store_schedule_save(const struct light_state_data *data, void *user_data)
{
	ARG_UNUSED(user_data);
	if (data == NULL) {
		return;
	}

	k_mutex_lock(&store_lock, K_FOREVER);
	pending_data = *data;
	k_mutex_unlock(&store_lock);

	(void)k_work_reschedule(&save_work, K_MSEC(SAVE_DEBOUNCE_MS));
}

int nvs_store_erase(void)
{
	(void)k_work_cancel_delayable(&save_work);
	int err = settings_delete(SETTINGS_KEY_STATE);
	if (err != 0 && err != -ENOENT) {
		LOG_ERR("Failed to delete state (err %d)", err);
		return err;
	}
	return 0;
}
