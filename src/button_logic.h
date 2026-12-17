#ifndef MICKEY_LIGHT_BUTTON_LOGIC_H_
#define MICKEY_LIGHT_BUTTON_LOGIC_H_

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define BUTTON_DEFAULT_DEBOUNCE_MS     30U
#define BUTTON_DEFAULT_PAIRING_HOLD_MS 5000U
#define BUTTON_DEFAULT_RESET_HOLD_MS   10000U

enum button_event {
	BUTTON_EVENT_NONE = 0,
	BUTTON_EVENT_SHORT_PRESS,
	BUTTON_EVENT_PAIRING,
	BUTTON_EVENT_FACTORY_RESET,
};

struct button_logic_config {
	uint32_t debounce_ms;
	uint32_t pairing_hold_ms;
	uint32_t reset_hold_ms;
};

struct button_logic_ctx {
	struct button_logic_config cfg;
	bool raw_pressed;
	bool debounced_pressed;
	bool pairing_fired;
	bool reset_fired;
	uint32_t last_raw_change_ms;
	uint32_t press_start_ms;
};

/**
 * @brief Initialize button debounce and gesture state machine.
 *
 * @param ctx Button logic context.
 * @param cfg Optional timing configuration (0 values fall back to defaults).
 */
void button_logic_init(struct button_logic_ctx *ctx, const struct button_logic_config *cfg);

/**
 * @brief Process current logical button state at timestamp now_ms.
 *
 * @param ctx     Button logic context.
 * @param pressed True when button is logically pressed (active-low normalized).
 * @param now_ms  Monotonic timestamp in milliseconds.
 * @return Gesture event triggered on this update, or BUTTON_EVENT_NONE.
 */
enum button_event button_logic_update(struct button_logic_ctx *ctx, bool pressed, uint32_t now_ms);

/**
 * @brief Return debounced pressed state.
 */
bool button_logic_is_pressed(const struct button_logic_ctx *ctx);

#ifdef __cplusplus
}
#endif

#endif /* MICKEY_LIGHT_BUTTON_LOGIC_H_ */
