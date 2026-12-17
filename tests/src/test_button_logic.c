#include <zephyr/ztest.h>

#include "button_logic.h"

ZTEST(button_logic_suite, test_debounce_rejects_glitches)
{
	struct button_logic_ctx ctx;
	button_logic_init(&ctx, NULL);

	/* 10 ms glitch -> ignored */
	zassert_equal(button_logic_update(&ctx, true, 0U), BUTTON_EVENT_NONE);
	zassert_equal(button_logic_update(&ctx, true, 10U), BUTTON_EVENT_NONE);
	zassert_equal(button_logic_update(&ctx, false, 15U), BUTTON_EVENT_NONE);
	zassert_equal(button_logic_update(&ctx, false, 100U), BUTTON_EVENT_NONE);
	zassert_false(button_logic_is_pressed(&ctx));

	/* Confirmed press (>= 30 ms) followed by confirmed release -> SHORT_PRESS */
	zassert_equal(button_logic_update(&ctx, true, 200U), BUTTON_EVENT_NONE);
	zassert_equal(button_logic_update(&ctx, true, 230U), BUTTON_EVENT_NONE);
	zassert_true(button_logic_is_pressed(&ctx));

	zassert_equal(button_logic_update(&ctx, false, 280U), BUTTON_EVENT_NONE);
	zassert_equal(button_logic_update(&ctx, false, 310U), BUTTON_EVENT_SHORT_PRESS);
	zassert_false(button_logic_is_pressed(&ctx));
}

ZTEST(button_logic_suite, test_release_bounce_does_not_retrigger)
{
	struct button_logic_ctx ctx;
	button_logic_init(&ctx, NULL);

	zassert_equal(button_logic_update(&ctx, true, 0U), BUTTON_EVENT_NONE);
	zassert_equal(button_logic_update(&ctx, true, 30U), BUTTON_EVENT_NONE);

	/* Release with 5 ms bounce back to true, then settled false */
	zassert_equal(button_logic_update(&ctx, false, 100U), BUTTON_EVENT_NONE);
	zassert_equal(button_logic_update(&ctx, true, 105U), BUTTON_EVENT_NONE);
	zassert_equal(button_logic_update(&ctx, false, 110U), BUTTON_EVENT_NONE);
	zassert_equal(button_logic_update(&ctx, false, 140U), BUTTON_EVENT_SHORT_PRESS);

	/* Settled idle produces no extra event */
	zassert_equal(button_logic_update(&ctx, false, 200U), BUTTON_EVENT_NONE);
}

ZTEST(button_logic_suite, test_pairing_hold_5s_suppresses_short_press)
{
	struct button_logic_ctx ctx;
	button_logic_init(&ctx, NULL);

	zassert_equal(button_logic_update(&ctx, true, 100U), BUTTON_EVENT_NONE);
	zassert_equal(button_logic_update(&ctx, true, 130U), BUTTON_EVENT_NONE); /* press_start = 130 */

	zassert_equal(button_logic_update(&ctx, true, 5129U), BUTTON_EVENT_NONE);
	zassert_equal(button_logic_update(&ctx, true, 5130U), BUTTON_EVENT_PAIRING);

	/* Holding longer (below 10 s) does not re-fire pairing */
	zassert_equal(button_logic_update(&ctx, true, 7000U), BUTTON_EVENT_NONE);

	/* Releasing after pairing must NOT trigger short press */
	zassert_equal(button_logic_update(&ctx, false, 7010U), BUTTON_EVENT_NONE);
	zassert_equal(button_logic_update(&ctx, false, 7040U), BUTTON_EVENT_NONE);

	/* Next short press works normally */
	zassert_equal(button_logic_update(&ctx, true, 8000U), BUTTON_EVENT_NONE);
	zassert_equal(button_logic_update(&ctx, true, 8030U), BUTTON_EVENT_NONE);
	zassert_equal(button_logic_update(&ctx, false, 8100U), BUTTON_EVENT_NONE);
	zassert_equal(button_logic_update(&ctx, false, 8130U), BUTTON_EVENT_SHORT_PRESS);
}

ZTEST(button_logic_suite, test_factory_reset_hold_10s_and_null_guard)
{
	struct button_logic_ctx ctx;
	button_logic_init(&ctx, NULL);

	zassert_equal(button_logic_update(&ctx, true, 0U), BUTTON_EVENT_NONE);
	zassert_equal(button_logic_update(&ctx, true, 30U), BUTTON_EVENT_NONE); /* press_start = 30 */

	zassert_equal(button_logic_update(&ctx, true, 5030U), BUTTON_EVENT_PAIRING);
	zassert_equal(button_logic_update(&ctx, true, 10029U), BUTTON_EVENT_NONE);
	zassert_equal(button_logic_update(&ctx, true, 10030U), BUTTON_EVENT_FACTORY_RESET);

	/* Releasing does not fire reset or short press again */
	zassert_equal(button_logic_update(&ctx, true, 11000U), BUTTON_EVENT_NONE);
	zassert_equal(button_logic_update(&ctx, false, 11010U), BUTTON_EVENT_NONE);
	zassert_equal(button_logic_update(&ctx, false, 11040U), BUTTON_EVENT_NONE);

	/* NULL safety */
	button_logic_init(NULL, NULL);
	zassert_equal(button_logic_update(NULL, true, 0U), BUTTON_EVENT_NONE);
	zassert_false(button_logic_is_pressed(NULL));
}

ZTEST_SUITE(button_logic_suite, NULL, NULL, NULL, NULL, NULL);
