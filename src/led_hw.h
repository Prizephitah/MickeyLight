#ifndef MICKEY_LIGHT_LED_HW_H_
#define MICKEY_LIGHT_LED_HW_H_

#include "led_effects.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Callback supplying the current render parameters safely.
 */
typedef void (*led_hw_get_params_fn)(struct led_render_params *out, void *user_data);

/**
 * @brief Initialize WS2812B SPI3 LED strip hardware and periodic render timer.
 *
 * @param get_params Callback returning the current render parameters.
 * @param user_data  Opaque pointer passed to get_params.
 * @return 0 on success, negative errno on failure.
 */
int led_hw_init(led_hw_get_params_fn get_params, void *user_data);

/**
 * @brief Request an immediate strip refresh outside the periodic frame tick.
 */
void led_hw_trigger_render(void);

#ifdef __cplusplus
}
#endif

#endif /* MICKEY_LIGHT_LED_HW_H_ */
