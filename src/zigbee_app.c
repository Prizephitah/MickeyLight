#include "zigbee_app.h"

#include <string.h>

#include <zephyr/logging/log.h>
#include <zephyr/settings/settings.h>

#include <zboss_api.h>
#include <zboss_api_addons.h>
#include <zb_nrf_platform.h>
#include <zb_ha_on_off_output.h>
#include <zb_ha_on_off_switch.h>
#include <zcl/zb_zcl_color_control.h>
#include <addons/zcl/zb_zcl_color_control_addons.h>
#include <zigbee/zigbee_app_utils.h>
#include <zigbee/zigbee_error_handler.h>
#ifdef CONFIG_ZIGBEE_SCENES
#include <zigbee/zigbee_zcl_scenes.h>
#endif

#include "led_hw.h"
#include "zb_extended_color_light.h"
#include "zigbee_adapter.h"

#ifndef ZB_ROUTER_ROLE
#error "Mickey Light must be compiled with CONFIG_ZIGBEE_ROLE_ROUTER=y"
#endif

LOG_MODULE_REGISTER(zigbee_app, LOG_LEVEL_INF);

#ifndef MICKEYLIGHT_SW_VER_STR
#define MICKEYLIGHT_SW_VER_STR "dev-unknown"
#endif

#define BASIC_APP_VERSION   1
#define BASIC_STACK_VERSION 10
#define BASIC_HW_VERSION    1
#define BASIC_MANUF_NAME    "MickeyLight"
#define BASIC_MODEL_ID      "MickeyLight_v1"
#define BASIC_DATE_CODE     "20261217"
#define BASIC_LOCATION_DESC "Living Room"

/* Shared Basic cluster attributes */
struct zb_app_ctx {
	zb_zcl_basic_attrs_ext_t basic;
	zb_zcl_identify_attrs_t identify_ep1;
	zb_zcl_groups_attrs_t groups_ep1;
	zb_zcl_scenes_attrs_t scenes_ep1;

	/* EP1 On/Off + StartUpOnOff */
	zb_bool_t ep1_on_off;
	zb_bool_t ep1_global_scene_ctrl;
	zb_uint16_t ep1_on_time;
	zb_uint16_t ep1_off_wait_time;
	zb_uint8_t ep1_startup_on_off;

	/* EP1 Level Control + StartUpCurrentLevel */
	zb_uint8_t ep1_level;
	zb_uint16_t ep1_level_rem_time;
	zb_uint8_t ep1_level_options;
	zb_uint8_t ep1_startup_level;

	/* EP1 Color Control */
	zb_zcl_color_control_attrs_ext_t ep1_color;

	/* EP2 On/Off Switch Client */
	zb_zcl_identify_attrs_t identify_ep2;
	zb_uint8_t ep2_switch_type;
	zb_uint8_t ep2_switch_actions;

	/* EP3 Slow Twinkle Output */
	zb_zcl_identify_attrs_t identify_ep3;
	zb_zcl_groups_attrs_t groups_ep3;
	zb_zcl_scenes_attrs_t scenes_ep3;
	zb_bool_t ep3_on_off;

	/* EP4 Rainbow Chase Output */
	zb_zcl_identify_attrs_t identify_ep4;
	zb_zcl_groups_attrs_t groups_ep4;
	zb_zcl_scenes_attrs_t scenes_ep4;
	zb_bool_t ep4_on_off;
};

static struct zb_app_ctx dev_ctx;
static struct light_state_ctx *g_state;
static struct k_mutex *g_state_lock;

/* Basic attributes */
ZB_ZCL_DECLARE_BASIC_ATTRIB_LIST_EXT(
	basic_attr_list,
	&dev_ctx.basic.zcl_version,
	&dev_ctx.basic.app_version,
	&dev_ctx.basic.stack_version,
	&dev_ctx.basic.hw_version,
	dev_ctx.basic.mf_name,
	dev_ctx.basic.model_id,
	dev_ctx.basic.date_code,
	&dev_ctx.basic.power_source,
	dev_ctx.basic.location_id,
	&dev_ctx.basic.ph_env,
	dev_ctx.basic.sw_ver);

/* Endpoint 1 attribute lists */
ZB_ZCL_DECLARE_IDENTIFY_ATTRIB_LIST(ep1_identify_attrs, &dev_ctx.identify_ep1.identify_time);
ZB_ZCL_DECLARE_GROUPS_ATTRIB_LIST(ep1_groups_attrs, &dev_ctx.groups_ep1.name_support);
ZB_ZCL_DECLARE_SCENES_ATTRIB_LIST(
	ep1_scenes_attrs,
	&dev_ctx.scenes_ep1.scene_count,
	&dev_ctx.scenes_ep1.current_scene,
	&dev_ctx.scenes_ep1.current_group,
	&dev_ctx.scenes_ep1.scene_valid,
	&dev_ctx.scenes_ep1.name_support);

ZB_ZCL_START_DECLARE_ATTRIB_LIST_CLUSTER_REVISION(ep1_on_off_attrs, ZB_ZCL_ON_OFF)
ZB_ZCL_SET_ATTR_DESC(ZB_ZCL_ATTR_ON_OFF_ON_OFF_ID, (&dev_ctx.ep1_on_off))
ZB_ZCL_SET_ATTR_DESC(ZB_ZCL_ATTR_ON_OFF_GLOBAL_SCENE_CONTROL, (&dev_ctx.ep1_global_scene_ctrl))
ZB_ZCL_SET_ATTR_DESC(ZB_ZCL_ATTR_ON_OFF_ON_TIME, (&dev_ctx.ep1_on_time))
ZB_ZCL_SET_ATTR_DESC(ZB_ZCL_ATTR_ON_OFF_OFF_WAIT_TIME, (&dev_ctx.ep1_off_wait_time))
ZB_ZCL_SET_ATTR_DESC(ZB_ZCL_ATTR_ON_OFF_START_UP_ON_OFF, (&dev_ctx.ep1_startup_on_off))
ZB_ZCL_FINISH_DECLARE_ATTRIB_LIST;

ZB_ZCL_DECLARE_LEVEL_CONTROL_ATTRIB_LIST_EXT(
	ep1_level_attrs,
	&dev_ctx.ep1_level,
	&dev_ctx.ep1_level_rem_time,
	&dev_ctx.ep1_startup_level,
	&dev_ctx.ep1_level_options);

ZB_ZCL_DECLARE_COLOR_CONTROL_ATTRIB_LIST_EXT(
	ep1_color_attrs,
	&dev_ctx.ep1_color.set_color_info.current_hue,
	&dev_ctx.ep1_color.set_color_info.current_saturation,
	&dev_ctx.ep1_color.set_color_info.remaining_time,
	&dev_ctx.ep1_color.set_color_info.current_X,
	&dev_ctx.ep1_color.set_color_info.current_Y,
	&dev_ctx.ep1_color.set_color_info.color_temperature,
	&dev_ctx.ep1_color.set_color_info.color_mode,
	&dev_ctx.ep1_color.set_color_info.options,
	&dev_ctx.ep1_color.set_defined_primaries_info.number_primaries,
	&dev_ctx.ep1_color.set_defined_primaries_info.primary_1_X,
	&dev_ctx.ep1_color.set_defined_primaries_info.primary_1_Y,
	&dev_ctx.ep1_color.set_defined_primaries_info.primary_1_intensity,
	&dev_ctx.ep1_color.set_defined_primaries_info.primary_2_X,
	&dev_ctx.ep1_color.set_defined_primaries_info.primary_2_Y,
	&dev_ctx.ep1_color.set_defined_primaries_info.primary_2_intensity,
	&dev_ctx.ep1_color.set_defined_primaries_info.primary_3_X,
	&dev_ctx.ep1_color.set_defined_primaries_info.primary_3_Y,
	&dev_ctx.ep1_color.set_defined_primaries_info.primary_3_intensity,
	&dev_ctx.ep1_color.set_additional_defined_primaries_info.primary_4_X,
	&dev_ctx.ep1_color.set_additional_defined_primaries_info.primary_4_Y,
	&dev_ctx.ep1_color.set_additional_defined_primaries_info.primary_4_intensity,
	&dev_ctx.ep1_color.set_additional_defined_primaries_info.primary_5_X,
	&dev_ctx.ep1_color.set_additional_defined_primaries_info.primary_5_Y,
	&dev_ctx.ep1_color.set_additional_defined_primaries_info.primary_5_intensity,
	&dev_ctx.ep1_color.set_additional_defined_primaries_info.primary_6_X,
	&dev_ctx.ep1_color.set_additional_defined_primaries_info.primary_6_Y,
	&dev_ctx.ep1_color.set_additional_defined_primaries_info.primary_6_intensity,
	&dev_ctx.ep1_color.set_color_info.enhanced_current_hue,
	&dev_ctx.ep1_color.set_color_info.enhanced_color_mode,
	&dev_ctx.ep1_color.set_color_info.color_loop_active,
	&dev_ctx.ep1_color.set_color_info.color_loop_direction,
	&dev_ctx.ep1_color.set_color_info.color_loop_time,
	&dev_ctx.ep1_color.set_color_info.color_loop_start_enhanced_hue,
	&dev_ctx.ep1_color.set_color_info.color_loop_stored_enhanced_hue,
	&dev_ctx.ep1_color.set_color_info.color_capabilities,
	&dev_ctx.ep1_color.set_color_info.color_temp_physical_min_mireds,
	&dev_ctx.ep1_color.set_color_info.color_temp_physical_max_mireds,
	&dev_ctx.ep1_color.set_color_info.couple_color_temp_to_level_min_mireds,
	&dev_ctx.ep1_color.set_color_info.start_up_color_temp_mireds);

ZB_DECLARE_EXTENDED_COLOR_LIGHT_CLUSTER_LIST(
	ep1_clusters,
	basic_attr_list,
	ep1_identify_attrs,
	ep1_groups_attrs,
	ep1_scenes_attrs,
	ep1_on_off_attrs,
	ep1_level_attrs,
	ep1_color_attrs);

ZB_DECLARE_EXTENDED_COLOR_LIGHT_EP(ep1_light, ZB_EP_LIGHT, ep1_clusters);

/* Endpoint 2: On/Off Switch Client (Button Events) */
ZB_ZCL_DECLARE_IDENTIFY_ATTRIB_LIST(ep2_identify_attrs, &dev_ctx.identify_ep2.identify_time);
ZB_ZCL_DECLARE_ON_OFF_SWITCH_CONFIGURATION_ATTRIB_LIST(
	ep2_switch_cfg_attrs,
	&dev_ctx.ep2_switch_type,
	&dev_ctx.ep2_switch_actions);

ZB_HA_DECLARE_ON_OFF_SWITCH_CLUSTER_LIST(
	ep2_clusters,
	ep2_switch_cfg_attrs,
	basic_attr_list,
	ep2_identify_attrs);

ZB_HA_DECLARE_ON_OFF_SWITCH_EP(ep2_button, ZB_EP_BUTTON, ep2_clusters);

/* Endpoint 3: Slow Twinkle On/Off Output */
ZB_ZCL_DECLARE_IDENTIFY_ATTRIB_LIST(ep3_identify_attrs, &dev_ctx.identify_ep3.identify_time);
ZB_ZCL_DECLARE_GROUPS_ATTRIB_LIST(ep3_groups_attrs, &dev_ctx.groups_ep3.name_support);
ZB_ZCL_DECLARE_SCENES_ATTRIB_LIST(
	ep3_scenes_attrs,
	&dev_ctx.scenes_ep3.scene_count,
	&dev_ctx.scenes_ep3.current_scene,
	&dev_ctx.scenes_ep3.current_group,
	&dev_ctx.scenes_ep3.scene_valid,
	&dev_ctx.scenes_ep3.name_support);
ZB_ZCL_DECLARE_ON_OFF_ATTRIB_LIST(ep3_on_off_attrs, &dev_ctx.ep3_on_off);

ZB_HA_DECLARE_ON_OFF_OUTPUT_CLUSTER_LIST(
	ep3_clusters,
	ep3_on_off_attrs,
	basic_attr_list,
	ep3_identify_attrs,
	ep3_groups_attrs,
	ep3_scenes_attrs);

ZB_HA_DECLARE_ON_OFF_OUTPUT_EP(ep3_twinkle, ZB_EP_EFFECT_TWINKLE, ep3_clusters);

/* Endpoint 4: Rainbow Chase On/Off Output */
ZB_ZCL_DECLARE_IDENTIFY_ATTRIB_LIST(ep4_identify_attrs, &dev_ctx.identify_ep4.identify_time);
ZB_ZCL_DECLARE_GROUPS_ATTRIB_LIST(ep4_groups_attrs, &dev_ctx.groups_ep4.name_support);
ZB_ZCL_DECLARE_SCENES_ATTRIB_LIST(
	ep4_scenes_attrs,
	&dev_ctx.scenes_ep4.scene_count,
	&dev_ctx.scenes_ep4.current_scene,
	&dev_ctx.scenes_ep4.current_group,
	&dev_ctx.scenes_ep4.scene_valid,
	&dev_ctx.scenes_ep4.name_support);
ZB_ZCL_DECLARE_ON_OFF_ATTRIB_LIST(ep4_on_off_attrs, &dev_ctx.ep4_on_off);

ZB_HA_DECLARE_ON_OFF_OUTPUT_CLUSTER_LIST(
	ep4_clusters,
	ep4_on_off_attrs,
	basic_attr_list,
	ep4_identify_attrs,
	ep4_groups_attrs,
	ep4_scenes_attrs);

/* Endpoint 4 uses the already-declared zb_af_simple_desc_5_0_t from Endpoint 3 */
static ZB_AF_SIMPLE_DESC_TYPE(ZB_HA_ON_OFF_OUTPUT_IN_CLUSTER_NUM,
			      ZB_HA_ON_OFF_OUTPUT_OUT_CLUSTER_NUM) simple_desc_ep4_rainbow = {
	ZB_EP_EFFECT_RAINBOW,
	ZB_AF_HA_PROFILE_ID,
	ZB_HA_ON_OFF_OUTPUT_DEVICE_ID,
	ZB_HA_DEVICE_VER_ON_OFF_OUTPUT,
	0,
	ZB_HA_ON_OFF_OUTPUT_IN_CLUSTER_NUM,
	ZB_HA_ON_OFF_OUTPUT_OUT_CLUSTER_NUM,
	{
		ZB_ZCL_CLUSTER_ID_BASIC,
		ZB_ZCL_CLUSTER_ID_IDENTIFY,
		ZB_ZCL_CLUSTER_ID_ON_OFF,
		ZB_ZCL_CLUSTER_ID_GROUPS,
		ZB_ZCL_CLUSTER_ID_SCENES,
	}
};
ZBOSS_DEVICE_DECLARE_REPORTING_CTX(reporting_infoep4_rainbow,
				   ZB_HA_ON_OFF_OUTPUT_REPORT_ATTR_COUNT);
ZB_AF_DECLARE_ENDPOINT_DESC(
	ep4_rainbow,
	ZB_EP_EFFECT_RAINBOW,
	ZB_AF_HA_PROFILE_ID,
	0,
	NULL,
	ZB_ZCL_ARRAY_SIZE(ep4_clusters, zb_zcl_cluster_desc_t),
	ep4_clusters,
	(zb_af_simple_desc_1_1_t *)&simple_desc_ep4_rainbow,
	ZB_HA_ON_OFF_OUTPUT_REPORT_ATTR_COUNT,
	reporting_infoep4_rainbow,
	0,
	NULL);

ZBOSS_DECLARE_DEVICE_CTX_4_EP(
	mickey_light_ctx,
	ep1_light,
	ep2_button,
	ep3_twinkle,
	ep4_rainbow);

static void sync_zboss_attrs_cb(zb_cb_param_t param)
{
	ZVUNUSED(param);
	if (g_state == NULL || g_state_lock == NULL) {
		return;
	}

	struct zigbee_attr_snapshot snap = {0};

	k_mutex_lock(g_state_lock, K_FOREVER);
	zigbee_adapter_build_snapshot(&g_state->data, &snap);
	k_mutex_unlock(g_state_lock);

	zb_bool_t ep1_on = snap.ep1_on ? ZB_TRUE : ZB_FALSE;
	zb_uint8_t ep1_lvl = snap.ep1_level;
	zb_bool_t ep3_on = snap.ep3_twinkle_on ? ZB_TRUE : ZB_FALSE;
	zb_bool_t ep4_on = snap.ep4_rainbow_on ? ZB_TRUE : ZB_FALSE;

	ZB_ZCL_SET_ATTRIBUTE(ZB_EP_LIGHT, ZB_ZCL_CLUSTER_ID_ON_OFF,
			     ZB_ZCL_CLUSTER_SERVER_ROLE, ZB_ZCL_ATTR_ON_OFF_ON_OFF_ID,
			     (zb_uint8_t *)&ep1_on, ZB_FALSE);

	ZB_ZCL_SET_ATTRIBUTE(ZB_EP_LIGHT, ZB_ZCL_CLUSTER_ID_LEVEL_CONTROL,
			     ZB_ZCL_CLUSTER_SERVER_ROLE, ZB_ZCL_ATTR_LEVEL_CONTROL_CURRENT_LEVEL_ID,
			     (zb_uint8_t *)&ep1_lvl, ZB_FALSE);

	ZB_ZCL_SET_ATTRIBUTE(ZB_EP_EFFECT_TWINKLE, ZB_ZCL_CLUSTER_ID_ON_OFF,
			     ZB_ZCL_CLUSTER_SERVER_ROLE, ZB_ZCL_ATTR_ON_OFF_ON_OFF_ID,
			     (zb_uint8_t *)&ep3_on, ZB_FALSE);

	ZB_ZCL_SET_ATTRIBUTE(ZB_EP_EFFECT_RAINBOW, ZB_ZCL_CLUSTER_ID_ON_OFF,
			     ZB_ZCL_CLUSTER_SERVER_ROLE, ZB_ZCL_ATTR_ON_OFF_ON_OFF_ID,
			     (zb_uint8_t *)&ep4_on, ZB_FALSE);
}

static void init_clusters_attrs(void)
{
	dev_ctx.basic.zcl_version = ZB_ZCL_VERSION;
	dev_ctx.basic.app_version = BASIC_APP_VERSION;
	dev_ctx.basic.stack_version = BASIC_STACK_VERSION;
	dev_ctx.basic.hw_version = BASIC_HW_VERSION;
	ZB_ZCL_SET_STRING_VAL(dev_ctx.basic.mf_name, BASIC_MANUF_NAME,
			      ZB_ZCL_STRING_CONST_SIZE(BASIC_MANUF_NAME));
	ZB_ZCL_SET_STRING_VAL(dev_ctx.basic.model_id, BASIC_MODEL_ID,
			      ZB_ZCL_STRING_CONST_SIZE(BASIC_MODEL_ID));
	ZB_ZCL_SET_STRING_VAL(dev_ctx.basic.date_code, BASIC_DATE_CODE,
			      ZB_ZCL_STRING_CONST_SIZE(BASIC_DATE_CODE));
	dev_ctx.basic.power_source = ZB_ZCL_BASIC_POWER_SOURCE_DC_SOURCE;
	ZB_ZCL_SET_STRING_VAL(dev_ctx.basic.location_id, BASIC_LOCATION_DESC,
			      ZB_ZCL_STRING_CONST_SIZE(BASIC_LOCATION_DESC));
	dev_ctx.basic.ph_env = ZB_ZCL_BASIC_ENV_UNSPECIFIED;

	size_t sw_ver_len = strlen(MICKEYLIGHT_SW_VER_STR);
	size_t sw_ver_max = sizeof(dev_ctx.basic.sw_ver) - 1U;
	if (sw_ver_len > sw_ver_max) {
		sw_ver_len = sw_ver_max;
	}
	ZB_ZCL_SET_STRING_VAL(dev_ctx.basic.sw_ver, MICKEYLIGHT_SW_VER_STR,
			      (zb_uint8_t)sw_ver_len);

	struct zigbee_attr_snapshot snap = {0};

	k_mutex_lock(g_state_lock, K_FOREVER);
	zigbee_adapter_build_snapshot(&g_state->data, &snap);
	k_mutex_unlock(g_state_lock);

	/* EP1 On/Off */
	dev_ctx.ep1_on_off = snap.ep1_on ? ZB_TRUE : ZB_FALSE;
	dev_ctx.ep1_global_scene_ctrl = ZB_TRUE;
	dev_ctx.ep1_startup_on_off = ZB_ZCL_ON_OFF_START_UP_ON_OFF_IS_PREVIOUS;

	/* EP1 Level */
	dev_ctx.ep1_level = snap.ep1_level;
	dev_ctx.ep1_startup_level = 0xFFU; /* Restore previous */

	/* EP1 Color Control */
	dev_ctx.ep1_color.set_color_info.current_hue = snap.ep1_hue;
	dev_ctx.ep1_color.set_color_info.current_saturation = snap.ep1_sat;
	dev_ctx.ep1_color.set_color_info.current_X = snap.ep1_x;
	dev_ctx.ep1_color.set_color_info.current_Y = snap.ep1_y;
	dev_ctx.ep1_color.set_color_info.color_temperature = snap.ep1_mireds;
	dev_ctx.ep1_color.set_color_info.color_mode = snap.ep1_color_mode;
	dev_ctx.ep1_color.set_color_info.enhanced_color_mode = snap.ep1_color_mode;
	dev_ctx.ep1_color.set_color_info.color_capabilities =
		ZB_ZCL_COLOR_CONTROL_CAPABILITIES_HUE_SATURATION |
		ZB_ZCL_COLOR_CONTROL_CAPABILITIES_X_Y |
		ZB_ZCL_COLOR_CONTROL_CAPABILITIES_COLOR_TEMP;
	dev_ctx.ep1_color.set_color_info.color_temp_physical_min_mireds = COLOR_MIREDS_COOL;
	dev_ctx.ep1_color.set_color_info.color_temp_physical_max_mireds = 500U;
	dev_ctx.ep1_color.set_color_info.couple_color_temp_to_level_min_mireds = COLOR_MIREDS_COOL;
	dev_ctx.ep1_color.set_color_info.start_up_color_temp_mireds =
		ZB_ZCL_COLOR_CONTROL_START_UP_COLOR_TEMPERATURE_USE_PREVIOUS_VALUE;

	/* EP2 Switch Config */
	dev_ctx.ep2_switch_type = ZB_ZCL_ON_OFF_SWITCH_CONFIGURATION_SWITCH_TYPE_MOMENTARY;
	dev_ctx.ep2_switch_actions = ZB_ZCL_ON_OFF_SWITCH_CONFIGURATION_SWITCH_ACTIONS_TOGGLE;

	/* EP3 & EP4 Effects */
	dev_ctx.ep3_on_off = snap.ep3_twinkle_on ? ZB_TRUE : ZB_FALSE;
	dev_ctx.ep4_on_off = snap.ep4_rainbow_on ? ZB_TRUE : ZB_FALSE;
}

static void identify_cb(zb_cb_param_t param)
{
	if (g_state == NULL || g_state_lock == NULL) {
		return;
	}

	k_mutex_lock(g_state_lock, K_FOREVER);
	light_state_set_status(g_state, (param != 0U) ? LED_STATUS_IDENTIFY : LED_STATUS_NONE);
	k_mutex_unlock(g_state_lock);

	led_hw_trigger_render();
}

static void zcl_device_cb(zb_cb_param_t param)
{
	zb_bufid_t bufid = (zb_bufid_t)param;
	zb_zcl_device_callback_param_t *cb_param =
		ZB_BUF_GET_PARAM(bufid, zb_zcl_device_callback_param_t);

	cb_param->status = RET_OK;

	switch (cb_param->device_cb_id) {
	case ZB_ZCL_LEVEL_CONTROL_SET_VALUE_CB_ID:
		if (cb_param->endpoint == ZB_EP_LIGHT) {
			zb_uint8_t lvl = (zb_uint8_t)cb_param->cb_param.level_control_set_value_param.new_value;

			k_mutex_lock(g_state_lock, K_FOREVER);
			zigbee_adapter_handle_level(g_state, lvl);
			k_mutex_unlock(g_state_lock);
		}
		break;

	case ZB_ZCL_SET_ATTR_VALUE_CB_ID: {
		zb_uint16_t cluster_id = cb_param->cb_param.set_attr_value_param.cluster_id;
		zb_uint16_t attr_id = cb_param->cb_param.set_attr_value_param.attr_id;

		if (cluster_id == ZB_ZCL_CLUSTER_ID_ON_OFF &&
		    attr_id == ZB_ZCL_ATTR_ON_OFF_ON_OFF_ID) {
			bool on = (cb_param->cb_param.set_attr_value_param.values.data8 != 0U);

			k_mutex_lock(g_state_lock, K_FOREVER);
			bool handled = zigbee_adapter_handle_on_off(g_state, cb_param->endpoint, on);
			k_mutex_unlock(g_state_lock);

			if (handled) {
				ZB_SCHEDULE_APP_CALLBACK(sync_zboss_attrs_cb, 0);
			} else {
				cb_param->status = RET_NOT_IMPLEMENTED;
			}
		} else if (cluster_id == ZB_ZCL_CLUSTER_ID_LEVEL_CONTROL &&
			   attr_id == ZB_ZCL_ATTR_LEVEL_CONTROL_CURRENT_LEVEL_ID &&
			   cb_param->endpoint == ZB_EP_LIGHT) {
			zb_uint8_t lvl = (zb_uint8_t)cb_param->cb_param.set_attr_value_param.values.data8;

			k_mutex_lock(g_state_lock, K_FOREVER);
			zigbee_adapter_handle_level(g_state, lvl);
			k_mutex_unlock(g_state_lock);
		} else if (cluster_id == ZB_ZCL_CLUSTER_ID_COLOR_CONTROL &&
			   cb_param->endpoint == ZB_EP_LIGHT) {
			zb_uint16_t val16 = cb_param->cb_param.set_attr_value_param.values.data16;

			if (attr_id == ZB_ZCL_ATTR_COLOR_CONTROL_CURRENT_HUE_ID ||
			    attr_id == ZB_ZCL_ATTR_COLOR_CONTROL_CURRENT_SATURATION_ID) {
				val16 = cb_param->cb_param.set_attr_value_param.values.data8;
			}

			k_mutex_lock(g_state_lock, K_FOREVER);
			bool handled = zigbee_adapter_handle_color_attr(g_state, attr_id, val16);
			k_mutex_unlock(g_state_lock);

			if (!handled) {
				cb_param->status = RET_NOT_IMPLEMENTED;
			}
		} else {
			cb_param->status = RET_NOT_IMPLEMENTED;
		}
		break;
	}

	default:
#ifdef CONFIG_ZIGBEE_SCENES
		if (zcl_scenes_cb(bufid) == ZB_FALSE) {
			cb_param->status = RET_NOT_IMPLEMENTED;
		}
#else
		cb_param->status = RET_NOT_IMPLEMENTED;
#endif
		break;
	}
}

void zboss_signal_handler(zb_cb_param_t param)
{
	zb_zdo_app_signal_hdr_t *sg_p = NULL;
	zb_zdo_app_signal_type_t sig = zb_get_app_signal(param, &sg_p);
	zb_ret_t status = ZB_GET_APP_SIGNAL_STATUS(param);

	switch (sig) {
	case ZB_BDB_SIGNAL_DEVICE_FIRST_START:
	case ZB_BDB_SIGNAL_DEVICE_REBOOT:
	case ZB_BDB_SIGNAL_STEERING:
		LOG_INF("Zigbee signal %d status=%d joined=%d ch=%u",
			(int)sig, (int)status, (int)ZB_JOINED(),
			(unsigned int)zb_get_current_channel());
		if (status == RET_OK && g_state != NULL && g_state_lock != NULL) {
			k_mutex_lock(g_state_lock, K_FOREVER);
			if (g_state->status == LED_STATUS_PAIRING) {
				light_state_set_status(g_state, LED_STATUS_NONE);
			}
			k_mutex_unlock(g_state_lock);
			led_hw_trigger_render();
		}
		break;
	case ZB_ZDO_SIGNAL_LEAVE:
		LOG_WRN("Zigbee left network (status=%d)", (int)status);
		break;
	default:
		break;
	}

	ZB_ERROR_CHECK(zigbee_default_signal_handler(param));

	if (param) {
		zb_buf_free(param);
	}
}

static void send_toggle_cb(zb_cb_param_t param)
{
	zb_bufid_t bufid = (zb_bufid_t)param;

	if (!ZB_JOINED()) {
		if (bufid) {
			zb_buf_free(bufid);
		}
		return;
	}

	if (!bufid) {
		zb_buf_get_out_delayed(send_toggle_cb);
		return;
	}

	/* Send On/Off Toggle from EP2 to coordinator (0x0000, EP1) so ZHA emits zha_event */
	zb_uint16_t coord_addr = 0x0000U;

	ZB_ZCL_ON_OFF_SEND_TOGGLE_REQ(
		bufid,
		coord_addr,
		ZB_APS_ADDR_MODE_16_ENDP_PRESENT,
		1U,
		ZB_EP_BUTTON,
		ZB_AF_HA_PROFILE_ID,
		ZB_ZCL_DISABLE_DEFAULT_RESPONSE,
		NULL);
}

static void start_pairing_cb(zb_cb_param_t param)
{
	ZVUNUSED(param);
	zb_bool_t started = bdb_start_top_level_commissioning(ZB_BDB_NETWORK_STEERING);
	LOG_INF("Zigbee network steering requested (started=%d, joined=%d, ch=%u)",
		(int)started, (int)ZB_JOINED(), (unsigned int)zb_get_current_channel());
}

int zigbee_app_init(struct light_state_ctx *state, struct k_mutex *state_lock)
{
	if (state == NULL || state_lock == NULL) {
		return -EINVAL;
	}

	g_state = state;
	g_state_lock = state_lock;

	ZB_ZCL_REGISTER_DEVICE_CB(zcl_device_cb);
	ZB_AF_REGISTER_DEVICE_CTX(&mickey_light_ctx);
	init_clusters_attrs();

	ZB_AF_SET_IDENTIFY_NOTIFICATION_HANDLER(ZB_EP_LIGHT, identify_cb);
	ZB_AF_SET_IDENTIFY_NOTIFICATION_HANDLER(ZB_EP_BUTTON, identify_cb);
	ZB_AF_SET_IDENTIFY_NOTIFICATION_HANDLER(ZB_EP_EFFECT_TWINKLE, identify_cb);
	ZB_AF_SET_IDENTIFY_NOTIFICATION_HANDLER(ZB_EP_EFFECT_RAINBOW, identify_cb);

#ifdef CONFIG_ZIGBEE_SCENES
	zcl_scenes_init();
	(void)settings_load();
#endif

	zigbee_enable();
	LOG_INF("Zigbee 3.0 Router started (4 ZHA endpoints registered)");
	return 0;
}

void zigbee_app_sync_state(void)
{
	ZB_SCHEDULE_APP_CALLBACK(sync_zboss_attrs_cb, 0);
}

void zigbee_app_send_button_toggle(void)
{
	ZB_SCHEDULE_APP_CALLBACK(send_toggle_cb, 0);
}

void zigbee_app_start_pairing(void)
{
	ZB_SCHEDULE_APP_CALLBACK(start_pairing_cb, 0);
}

void zigbee_app_factory_reset(void)
{
	ZB_SCHEDULE_APP_CALLBACK(zb_bdb_reset_via_local_action, 0);
}
