#ifndef MICKEY_LIGHT_NVS_STORE_H_
#define MICKEY_LIGHT_NVS_STORE_H_

#include <stdbool.h>

#include "light_state.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Initialize Zephyr settings / NVS storage backend for Mickey Light state.
 *
 * @return 0 on success, negative errno on failure.
 */
int nvs_store_init(void);

/**
 * @brief Load persisted light state from NVS.
 *
 * Matches light_state_ops::load signature.
 */
bool nvs_store_load(struct light_state_data *out, void *user_data);

/**
 * @brief Schedule a debounced write of light state to NVS.
 *
 * Matches light_state_ops::schedule_save signature.
 */
void nvs_store_schedule_save(const struct light_state_data *data, void *user_data);

/**
 * @brief Erase persisted light state from NVS (used during factory reset).
 */
int nvs_store_erase(void);

#ifdef __cplusplus
}
#endif

#endif /* MICKEY_LIGHT_NVS_STORE_H_ */
