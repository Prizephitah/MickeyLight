#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>

LOG_MODULE_REGISTER(mickey_light, LOG_LEVEL_INF);

int main(void)
{
	LOG_INF("Mickey Light starting (LEDs=%d)", CONFIG_MICKEYLIGHT_LED_COUNT);
	return 0;
}
