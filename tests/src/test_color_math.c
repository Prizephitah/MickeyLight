#include <zephyr/ztest.h>
#include "color_math.h"

ZTEST(color_math_suite, test_scale_rgb_boundaries)
{
	struct rgb8 in = {255U, 128U, 64U};
	struct rgb8 out = {0};

	color_scale_rgb(&in, 0U, &out);
	zassert_equal(out.r, 0U);
	zassert_equal(out.g, 0U);
	zassert_equal(out.b, 0U);

	color_scale_rgb(&in, 254U, &out);
	zassert_equal(out.r, 255U);
	zassert_equal(out.g, 128U);
	zassert_equal(out.b, 64U);

	/* Values > 254 clamp to full scale */
	color_scale_rgb(&in, 255U, &out);
	zassert_equal(out.r, 255U);
	zassert_equal(out.g, 128U);
	zassert_equal(out.b, 64U);

	/* Half brightness */
	color_scale_rgb(&in, 127U, &out);
	zassert_within(out.r, 128U, 1U);
	zassert_within(out.g, 64U, 1U);
	zassert_within(out.b, 32U, 1U);
}

ZTEST(color_math_suite, test_mireds_warm_and_cool_white)
{
	struct rgb8 warm = {0};
	struct rgb8 cool = {0};
	struct rgb8 off = {0};

	/* 2700 K = 370 mireds -> warm white (R > G > B) */
	color_mireds_to_rgb(COLOR_MIREDS_WARM, 254U, &warm);
	zassert_equal(warm.r, 255U);
	zassert_true(warm.r > warm.g, "Expected R > G for 2700K");
	zassert_true(warm.g > warm.b, "Expected G > B for 2700K");
	zassert_true(warm.b > 0U, "Expected non-zero B for warm white");

	/* 6500 K = 154 mireds -> cool white */
	color_mireds_to_rgb(COLOR_MIREDS_COOL, 254U, &cool);
	zassert_equal(cool.r, 255U);
	zassert_equal(cool.g, 255U);
	zassert_equal(cool.b, 255U);

	/* Level 0 turns off output */
	color_mireds_to_rgb(COLOR_MIREDS_WARM, 0U, &off);
	zassert_equal(off.r, 0U);
	zassert_equal(off.g, 0U);
	zassert_equal(off.b, 0U);
}

ZTEST(color_math_suite, test_hsv_deg_primaries_and_wrap)
{
	struct rgb8 c = {0};

	color_hsv_deg_to_rgb(0U, 100U, 254U, &c);
	zassert_equal(c.r, 255U);
	zassert_equal(c.g, 0U);
	zassert_equal(c.b, 0U);

	color_hsv_deg_to_rgb(120U, 100U, 254U, &c);
	zassert_equal(c.r, 0U);
	zassert_equal(c.g, 255U);
	zassert_equal(c.b, 0U);

	color_hsv_deg_to_rgb(240U, 100U, 254U, &c);
	zassert_equal(c.r, 0U);
	zassert_equal(c.g, 0U);
	zassert_equal(c.b, 255U);

	/* 360 deg wraps cleanly to 0 deg (red) */
	color_hsv_deg_to_rgb(360U, 100U, 254U, &c);
	zassert_equal(c.r, 255U);
	zassert_equal(c.g, 0U);
	zassert_equal(c.b, 0U);

	/* 0% saturation -> neutral white */
	color_hsv_deg_to_rgb(45U, 0U, 254U, &c);
	zassert_equal(c.r, 255U);
	zassert_equal(c.g, 255U);
	zassert_equal(c.b, 255U);
}

ZTEST(color_math_suite, test_zcl_hs_primaries)
{
	struct rgb8 c = {0};

	color_hs_to_rgb(0U, 254U, 254U, &c);
	zassert_equal(c.r, 255U);
	zassert_equal(c.g, 0U);
	zassert_equal(c.b, 0U);

	color_hs_to_rgb(85U, 254U, 254U, &c);
	zassert_true(c.r <= 2U);
	zassert_equal(c.g, 255U);
	zassert_true(c.b <= 4U);

	color_hs_to_rgb(170U, 254U, 254U, &c);
	zassert_true(c.r <= 8U);
	zassert_true(c.g <= 2U);
	zassert_equal(c.b, 255U);
}

ZTEST(color_math_suite, test_zcl_xy_primaries_and_zero_guard)
{
	struct rgb8 c = {0};

	/* sRGB Red (0.64, 0.33) -> (41943, 21627) */
	color_xy_to_rgb(41943U, 21627U, 254U, &c);
	zassert_equal(c.r, 255U);
	zassert_true(c.g <= 5U);
	zassert_true(c.b <= 5U);

	/* sRGB Green (0.30, 0.60) -> (19661, 39322) */
	color_xy_to_rgb(19661U, 39322U, 254U, &c);
	zassert_true(c.r <= 5U);
	zassert_equal(c.g, 255U);
	zassert_true(c.b <= 5U);

	/* sRGB Blue (0.15, 0.06) -> (9830, 3932) */
	color_xy_to_rgb(9830U, 3932U, 254U, &c);
	zassert_true(c.r <= 5U);
	zassert_true(c.g <= 5U);
	zassert_equal(c.b, 255U);

	/* D65 White (0.3127, 0.3290) -> (20493, 21561) */
	color_xy_to_rgb(20493U, 21561U, 254U, &c);
	zassert_within(c.r, 255U, 5U);
	zassert_within(c.g, 255U, 5U);
	zassert_within(c.b, 255U, 5U);

	/* Zero y guard */
	color_xy_to_rgb(20493U, 0U, 254U, &c);
	zassert_equal(c.r, 0U);
	zassert_equal(c.g, 0U);
	zassert_equal(c.b, 0U);
}

ZTEST_SUITE(color_math_suite, NULL, NULL, NULL, NULL, NULL);
