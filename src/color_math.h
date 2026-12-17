#ifndef MICKEY_LIGHT_COLOR_MATH_H_
#define MICKEY_LIGHT_COLOR_MATH_H_

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define COLOR_ZCL_MAX_LEVEL 254U
#define COLOR_ZCL_MAX_HUE   254U
#define COLOR_ZCL_MAX_SAT   254U

#define COLOR_MIREDS_COOL   154U /* ~6500 K */
#define COLOR_MIREDS_WARM   370U /* ~2700 K */

/**
 * @brief 8-bit RGB color tuple.
 */
struct rgb8 {
	uint8_t r;
	uint8_t g;
	uint8_t b;
};

/**
 * @brief Scale an RGB color by ZCL level (0..254).
 *
 * Values above COLOR_ZCL_MAX_LEVEL are clamped to COLOR_ZCL_MAX_LEVEL.
 *
 * @param in    Input unscaled RGB color.
 * @param level Brightness level (0 = off, 254 = full brightness).
 * @param out   Output scaled RGB color.
 */
void color_scale_rgb(const struct rgb8 *in, uint8_t level, struct rgb8 *out);

/**
 * @brief Convert HSV (hue in degrees, saturation in percent) to scaled RGB.
 *
 * @param hue_deg Hue angle in degrees (wrapped modulo 360).
 * @param sat_pct Saturation percentage (0..100, clamped above 100).
 * @param level   ZCL brightness level (0..254).
 * @param out     Output scaled RGB color.
 */
void color_hsv_deg_to_rgb(uint16_t hue_deg, uint8_t sat_pct, uint8_t level, struct rgb8 *out);

/**
 * @brief Convert Zigbee ZCL Hue/Saturation to scaled RGB.
 *
 * @param zcl_hue ZCL CurrentHue (0..254, clamped above 254).
 * @param zcl_sat ZCL CurrentSaturation (0..254, clamped above 254).
 * @param level   ZCL brightness level (0..254).
 * @param out     Output scaled RGB color.
 */
void color_hs_to_rgb(uint8_t zcl_hue, uint8_t zcl_sat, uint8_t level, struct rgb8 *out);

/**
 * @brief Convert Zigbee ColorTemperatureMireds to scaled RGB.
 *
 * Approximates white color temperature between 6500 K (154 mireds) and
 * 2700 K (370 mireds), clamping outside [154, 500].
 *
 * @param mireds Color temperature in mireds (1000000 / Kelvin).
 * @param level  ZCL brightness level (0..254).
 * @param out    Output scaled RGB color.
 */
void color_mireds_to_rgb(uint16_t mireds, uint8_t level, struct rgb8 *out);

/**
 * @brief Convert Zigbee CIE 1931 XY coordinates to scaled sRGB.
 *
 * @param zcl_x ZCL CurrentX (0..65535 representing 0.0..~1.0).
 * @param zcl_y ZCL CurrentY (0..65535 representing 0.0..~1.0).
 * @param level ZCL brightness level (0..254).
 * @param out   Output scaled RGB color.
 */
void color_xy_to_rgb(uint16_t zcl_x, uint16_t zcl_y, uint8_t level, struct rgb8 *out);

#ifdef __cplusplus
}
#endif

#endif /* MICKEY_LIGHT_COLOR_MATH_H_ */
