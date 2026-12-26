#include "color_math.h"

#include <stddef.h>

#define XY_FIXED_SCALE 10000LL

static uint8_t linear_ratio_to_u8(int64_t val, int64_t max_val)
{
	if (val <= 0 || max_val <= 0) {
		return 0U;
	}
	if (val >= max_val) {
		return 255U;
	}
	return (uint8_t)((val * 255LL + max_val / 2LL) / max_val);
}

static void hsv_sector_to_rgb(uint32_t sector_pos, uint8_t sat_u8, uint8_t level, struct rgb8 *out)
{
	/* sector_pos is in 0..1529 (6 sectors * 255 steps) */
	uint32_t sector = (sector_pos / 255U) % 6U;
	uint32_t rem = sector_pos % 255U;

	uint32_t inv_sat = 255U - sat_u8;
	uint32_t p = inv_sat;
	uint32_t q = 255U - ((sat_u8 * rem + 127U) / 255U);
	uint32_t t = 255U - ((sat_u8 * (255U - rem) + 127U) / 255U);

	struct rgb8 base = {0};

	switch (sector) {
	case 0:
		base.r = 255U;
		base.g = (uint8_t)t;
		base.b = (uint8_t)p;
		break;
	case 1:
		base.r = (uint8_t)q;
		base.g = 255U;
		base.b = (uint8_t)p;
		break;
	case 2:
		base.r = (uint8_t)p;
		base.g = 255U;
		base.b = (uint8_t)t;
		break;
	case 3:
		base.r = (uint8_t)p;
		base.g = (uint8_t)q;
		base.b = 255U;
		break;
	case 4:
		base.r = (uint8_t)t;
		base.g = (uint8_t)p;
		base.b = 255U;
		break;
	default:
		base.r = 255U;
		base.g = (uint8_t)p;
		base.b = (uint8_t)q;
		break;
	}

	color_scale_rgb(&base, level, out);
}

void color_scale_rgb(const struct rgb8 *in, uint8_t level, struct rgb8 *out)
{
	if (in == NULL || out == NULL) {
		return;
	}

	if (level == 0U) {
		out->r = 0U;
		out->g = 0U;
		out->b = 0U;
		return;
	}

	if (level >= COLOR_ZCL_MAX_LEVEL) {
		*out = *in;
		return;
	}

	out->r = (uint8_t)(((uint32_t)in->r * level + (COLOR_ZCL_MAX_LEVEL / 2U)) / COLOR_ZCL_MAX_LEVEL);
	out->g = (uint8_t)(((uint32_t)in->g * level + (COLOR_ZCL_MAX_LEVEL / 2U)) / COLOR_ZCL_MAX_LEVEL);
	out->b = (uint8_t)(((uint32_t)in->b * level + (COLOR_ZCL_MAX_LEVEL / 2U)) / COLOR_ZCL_MAX_LEVEL);
}

void color_hsv_deg_to_rgb(uint16_t hue_deg, uint8_t sat_pct, uint8_t level, struct rgb8 *out)
{
	if (out == NULL) {
		return;
	}

	if (sat_pct > 100U) {
		sat_pct = 100U;
	}

	uint32_t h = (uint32_t)(hue_deg % 360U);
	uint32_t sector_pos = (h * 1530U + 180U) / 360U;
	if (sector_pos >= 1530U) {
		sector_pos = 0U;
	}

	uint8_t sat_u8 = (uint8_t)(((uint32_t)sat_pct * 255U + 50U) / 100U);
	hsv_sector_to_rgb(sector_pos, sat_u8, level, out);
}

void color_hs_to_rgb(uint8_t zcl_hue, uint8_t zcl_sat, uint8_t level, struct rgb8 *out)
{
	if (out == NULL) {
		return;
	}

	if (zcl_hue > COLOR_ZCL_MAX_HUE) {
		zcl_hue = COLOR_ZCL_MAX_HUE;
	}
	if (zcl_sat > COLOR_ZCL_MAX_SAT) {
		zcl_sat = COLOR_ZCL_MAX_SAT;
	}

	uint32_t sector_pos = ((uint32_t)zcl_hue * 1530U + (COLOR_ZCL_MAX_HUE / 2U)) / COLOR_ZCL_MAX_HUE;
	if (sector_pos >= 1530U) {
		sector_pos = 0U;
	}

	uint8_t sat_u8 = (uint8_t)(((uint32_t)zcl_sat * 255U + (COLOR_ZCL_MAX_SAT / 2U)) / COLOR_ZCL_MAX_SAT);
	hsv_sector_to_rgb(sector_pos, sat_u8, level, out);
}

void color_mireds_to_rgb(uint16_t mireds, uint8_t level, struct rgb8 *out)
{
	/*
	 * Linear PWM white-balance anchors for WS2812B LEDs (gamma-decoded from sRGB):
	 *   154 mireds (6500 K) -> (255, 255, 255)
	 *   250 mireds (4000 K) -> (255, 164,  95)
	 *   370 mireds (2700 K) -> (255, 103,  20)
	 *   500 mireds (2000 K) -> (255,  65,   2)
	 */
	static const uint16_t mired_pts[4] = {154U, 250U, 370U, 500U};
	static const uint8_t g_pts[4] = {255U, 164U, 103U, 65U};
	static const uint8_t b_pts[4] = {255U, 95U, 20U, 2U};

	if (out == NULL) {
		return;
	}

	if (mireds <= mired_pts[0]) {
		struct rgb8 base = {255U, g_pts[0], b_pts[0]};
		color_scale_rgb(&base, level, out);
		return;
	}
	if (mireds >= mired_pts[3]) {
		struct rgb8 base = {255U, g_pts[3], b_pts[3]};
		color_scale_rgb(&base, level, out);
		return;
	}

	struct rgb8 base = {255U, 255U, 255U};

	for (size_t i = 0U; i < 3U; i++) {
		if (mireds <= mired_pts[i + 1U]) {
			uint32_t span = (uint32_t)(mired_pts[i + 1U] - mired_pts[i]);
			uint32_t pos = (uint32_t)(mireds - mired_pts[i]);
			base.g = (uint8_t)(g_pts[i] - (((uint32_t)(g_pts[i] - g_pts[i + 1U]) * pos + span / 2U) / span));
			base.b = (uint8_t)(b_pts[i] - (((uint32_t)(b_pts[i] - b_pts[i + 1U]) * pos + span / 2U) / span));
			break;
		}
	}

	color_scale_rgb(&base, level, out);
}

void color_xy_to_rgb(uint16_t zcl_x, uint16_t zcl_y, uint8_t level, struct rgb8 *out)
{
	if (out == NULL) {
		return;
	}

	if (zcl_y == 0U || level == 0U) {
		out->r = 0U;
		out->g = 0U;
		out->b = 0U;
		return;
	}

	/* Convert ZCL 16-bit coordinates into fixed-point (scale 65536 -> X, Y, Z * 10000) */
	int64_t x = (int64_t)zcl_x;
	int64_t y = (int64_t)zcl_y;
	int64_t z = 65536LL - x - y;
	if (z < 0) {
		z = 0;
	}

	int64_t X = (x * XY_FIXED_SCALE) / y;
	int64_t Y = XY_FIXED_SCALE;
	int64_t Z = (z * XY_FIXED_SCALE) / y;

	/* D65 XYZ -> linear sRGB matrix (coefficients * 10000) */
	int64_t r_lin = (32406LL * X - 15372LL * Y - 4986LL * Z) / 10000LL;
	int64_t g_lin = (-9689LL * X + 18758LL * Y + 415LL * Z) / 10000LL;
	int64_t b_lin = (557LL * X - 2040LL * Y + 10570LL * Z) / 10000LL;

	if (r_lin < 0) {
		r_lin = 0;
	}
	if (g_lin < 0) {
		g_lin = 0;
	}
	if (b_lin < 0) {
		b_lin = 0;
	}

	int64_t max_c = r_lin;
	if (g_lin > max_c) {
		max_c = g_lin;
	}
	if (b_lin > max_c) {
		max_c = b_lin;
	}

	if (max_c == 0) {
		out->r = 0U;
		out->g = 0U;
		out->b = 0U;
		return;
	}

	/* Output linear RGB directly for linear-PWM WS2812B LEDs */
	struct rgb8 base = {
		.r = linear_ratio_to_u8(r_lin, max_c),
		.g = linear_ratio_to_u8(g_lin, max_c),
		.b = linear_ratio_to_u8(b_lin, max_c),
	};

	color_scale_rgb(&base, level, out);
}
