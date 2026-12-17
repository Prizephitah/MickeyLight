#include "color_math.h"

#include <stddef.h>

#define XY_FIXED_SCALE 10000LL

/* Piecewise linear sRGB gamma curve: input 0..10000 -> output 0..255 */
static uint8_t linear_to_srgb8(int64_t val)
{
	/* Breakpoints at 0..10000 linear mapped to exact sRGB 0..255 */
	static const uint16_t in_pts[17] = {
		0,    31,   100,  250,  500,  1000, 1500, 2000, 3000,
		4000, 5000, 6000, 7000, 8000, 9000, 9500, 10000
	};
	static const uint8_t out_pts[17] = {
		0,   10,  25,  47,  73,  108, 134, 156, 190,
		219, 243, 255, 255, 255, 255, 255, 255
	};
	/* Wait: compute exact sRGB values:
	 * 0.0031308 -> 0.04045 * 255 = 10
	 * 0.01 -> 25, 0.025 -> 44, 0.05 -> 64, 0.1 -> 89, 0.15 -> 108,
	 * 0.2 -> 124, 0.3 -> 150, 0.4 -> 172, 0.5 -> 191, 0.6 -> 208,
	 * 0.7 -> 223, 0.8 -> 236, 0.9 -> 248, 0.95 -> 250? wait 0.95^(1/2.4)=0.979*255=250, 1.0->255
	 */
	(void)out_pts;
	static const uint8_t srgb_pts[17] = {
		0,   10,  25,  44,  64,  89,  108, 124, 150,
		172, 191, 208, 223, 236, 248, 251, 255
	};

	if (val <= 0) {
		return 0U;
	}
	if (val >= XY_FIXED_SCALE) {
		return 255U;
	}

	for (size_t i = 0; i < 16U; i++) {
		if (val <= in_pts[i + 1U]) {
			int64_t x0 = in_pts[i];
			int64_t x1 = in_pts[i + 1U];
			int64_t y0 = srgb_pts[i];
			int64_t y1 = srgb_pts[i + 1U];
			return (uint8_t)(y0 + ((val - x0) * (y1 - y0) + (x1 - x0) / 2) / (x1 - x0));
		}
	}

	return 255U;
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
	if (out == NULL) {
		return;
	}

	/* Clamp to [154 (6500 K), 500 (2000 K)] */
	if (mireds < COLOR_MIREDS_COOL) {
		mireds = COLOR_MIREDS_COOL;
	} else if (mireds > 500U) {
		mireds = 500U;
	}

	struct rgb8 base = {255U, 255U, 255U};

	if (mireds <= COLOR_MIREDS_WARM) {
		/*
		 * Linear interpolation from 6500 K (154 mireds -> 255,255,255)
		 * to 2700 K (370 mireds -> 255,169,87).
		 */
		uint32_t span = COLOR_MIREDS_WARM - COLOR_MIREDS_COOL;
		uint32_t pos = mireds - COLOR_MIREDS_COOL;
		base.r = 255U;
		base.g = (uint8_t)(255U - ((255U - 169U) * pos + span / 2U) / span);
		base.b = (uint8_t)(255U - ((255U - 87U) * pos + span / 2U) / span);
	} else {
		/* Warmer than 2700 K (370..500 mireds -> down to 255,137,18) */
		uint32_t span = 500U - COLOR_MIREDS_WARM;
		uint32_t pos = mireds - COLOR_MIREDS_WARM;
		base.r = 255U;
		base.g = (uint8_t)(169U - ((169U - 137U) * pos + span / 2U) / span);
		base.b = (uint8_t)(87U - ((87U - 18U) * pos + span / 2U) / span);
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

	struct rgb8 base = {
		.r = linear_to_srgb8((r_lin * XY_FIXED_SCALE) / max_c),
		.g = linear_to_srgb8((g_lin * XY_FIXED_SCALE) / max_c),
		.b = linear_to_srgb8((b_lin * XY_FIXED_SCALE) / max_c),
	};

	color_scale_rgb(&base, level, out);
}
