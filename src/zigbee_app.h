#ifndef MICKEY_LIGHT_ZIGBEE_APP_H_
#define MICKEY_LIGHT_ZIGBEE_APP_H_

#include <zephyr/kernel.h>

#include "light_state.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Initialize Zigbee 3.0 Router stack, 4 ZHA endpoints, and start networking.
 *
 * @param state      Shared application light state context.
 * @param state_lock Mutex protecting state across main/ZBOSS/hardware workqueues.
 * @return 0 on success, negative errno on failure.
 */
int zigbee_app_init(struct light_state_ctx *state, struct k_mutex *state_lock);

/**
 * @brief Sync ZCL server attributes on EP1/EP3/EP4 after local state changes.
 */
void zigbee_app_sync_state(void);

/**
 * @brief Send On/Off Toggle command from Endpoint 2 to the Zigbee coordinator.
 */
void zigbee_app_send_button_toggle(void);

/**
 * @brief Trigger Zigbee pairing / network steering mode (5s button hold).
 */
void zigbee_app_start_pairing(void);

/**
 * @brief Perform Zigbee factory reset and return to pairing mode (10s button hold).
 */
void zigbee_app_factory_reset(void);

#ifdef __cplusplus
}
#endif

#endif /* MICKEY_LIGHT_ZIGBEE_APP_H_ */
