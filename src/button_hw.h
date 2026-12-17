#ifndef MICKEY_LIGHT_BUTTON_HW_H_
#define MICKEY_LIGHT_BUTTON_HW_H_

#include "button_logic.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef void (*button_hw_event_cb)(enum button_event evt, void *user_data);

/**
 * @brief Initialize GPIO button hardware (D1 / P0.03 active-low pull-up) and debounce worker.
 *
 * @param cb        Callback invoked on debounced button gesture events.
 * @param user_data Opaque pointer passed to cb.
 * @return 0 on success, negative errno on failure.
 */
int button_hw_init(button_hw_event_cb cb, void *user_data);

#ifdef __cplusplus
}
#endif

#endif /* MICKEY_LIGHT_BUTTON_HW_H_ */
