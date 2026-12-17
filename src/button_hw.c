#include "button_hw.h"

#include <zephyr/device.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>

LOG_MODULE_REGISTER(button_hw, LOG_LEVEL_INF);

#define BTN_NODE DT_ALIAS(sw0)
#define POLL_INTERVAL_MS 15U

static const struct gpio_dt_spec button_gpio = GPIO_DT_SPEC_GET(BTN_NODE, gpios);
static struct gpio_callback button_cb_data;
static struct k_work_delayable poll_work;

static struct button_logic_ctx btn_logic;
static button_hw_event_cb event_cb;
static void *event_user_data;

static void poll_work_handler(struct k_work *work)
{
	ARG_UNUSED(work);

	int val = gpio_pin_get_dt(&button_gpio);
	if (val < 0) {
		LOG_ERR("gpio_pin_get_dt failed (err %d)", val);
		return;
	}

	bool pressed = (val > 0);
	enum button_event evt = button_logic_update(&btn_logic, pressed, k_uptime_get_32());
	if (evt != BUTTON_EVENT_NONE && event_cb != NULL) {
		event_cb(evt, event_user_data);
	}

	/* Keep polling while pressed or settling through debounce */
	if (pressed || button_logic_is_pressed(&btn_logic) || btn_logic.raw_pressed) {
		(void)k_work_schedule(&poll_work, K_MSEC(POLL_INTERVAL_MS));
	}
}

static void button_isr(const struct device *dev, struct gpio_callback *cb, uint32_t pins)
{
	ARG_UNUSED(dev);
	ARG_UNUSED(cb);
	ARG_UNUSED(pins);

	(void)k_work_reschedule(&poll_work, K_NO_WAIT);
}

int button_hw_init(button_hw_event_cb cb, void *user_data)
{
	if (!gpio_is_ready_dt(&button_gpio)) {
		LOG_ERR("Button GPIO device not ready");
		return -ENODEV;
	}

	int err = gpio_pin_configure_dt(&button_gpio, GPIO_INPUT);
	if (err != 0) {
		LOG_ERR("gpio_pin_configure_dt failed (err %d)", err);
		return err;
	}

	err = gpio_pin_interrupt_configure_dt(&button_gpio, GPIO_INT_EDGE_BOTH);
	if (err != 0) {
		LOG_ERR("gpio_pin_interrupt_configure_dt failed (err %d)", err);
		return err;
	}

	event_cb = cb;
	event_user_data = user_data;
	button_logic_init(&btn_logic, NULL);

	k_work_init_delayable(&poll_work, poll_work_handler);
	gpio_init_callback(&button_cb_data, button_isr, BIT(button_gpio.pin));
	err = gpio_add_callback(button_gpio.port, &button_cb_data);
	if (err != 0) {
		LOG_ERR("gpio_add_callback failed (err %d)", err);
		return err;
	}

	LOG_INF("Button ready on %s pin %d", button_gpio.port->name, button_gpio.pin);
	return 0;
}
