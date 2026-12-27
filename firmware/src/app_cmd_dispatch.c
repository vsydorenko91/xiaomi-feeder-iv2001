/*
 * Shared command dispatch — spec/30-processes/web-ui.md, mqtt-protocol.md
 */

#include "app_cmd_dispatch.h"

#include <string.h>

#include "dispense.h"
#include "mqtt_config.h"
#include "mqtt_dispense_cmd.h"
#include "mqtt_feed_mode.h"
#include "mqtt_feed_overfill.h"
#include "mqtt_feed_daily.h"
#include "mqtt_power.h"
#include "mqtt_device.h"
#include "device_config.h"
#include "weigh_cli.h"
#include "mqtt_json.h"
#include "mqtt_schedule.h"
#include "app_log.h"
#include "schedule.h"
#include "schedule_cmd.h"

port_err_t app_cmd_dispatch(mqtt_route_kind_t route,
                            const void *payload,
                            size_t len,
                            const char *device_id)
{
    const char *body = payload;
    unsigned grams = 0u;

    switch (route) {
    case MQTT_ROUTE_CMD_DISPENSE:
        if (body != NULL && len > 0u) {
            if (mqtt_json_find_uint(body, len, "g", &grams)) {
                if (grams >= SCHEDULE_G_MIN && grams <= SCHEDULE_G_MAX) {
                    if (dispense_submit_grams((uint8_t)grams, DISPENSE_SOURCE_MQTT)
                            == DISPENSE_SUBMIT_OK) {
                        return PORT_OK;
                    }

                    return PORT_ERR_BUSY;
                }

                return PORT_ERR_INVALID_ARG;
            }

            if (mqtt_json_has_key(body, len, "g")) {
                return PORT_ERR_INVALID_ARG;
            }
        }

        {
            uint8_t portion_g = device_config_portion_g_get();
            dispense_submit_result_t r =
                portion_g != 0u
                    ? dispense_submit_grams(portion_g, DISPENSE_SOURCE_MQTT)
                    : dispense_submit_portions((uint8_t)MQTT_DISPENSE_DEFAULT_PORTIONS,
                                               DISPENSE_SOURCE_MQTT);

            return r == DISPENSE_SUBMIT_OK ? PORT_OK : PORT_ERR_BUSY;
        }

    case MQTT_ROUTE_CMD_DISPENSE_CANCEL:
        if (dispense_is_active()) {
            return PORT_ERR_NOT_SUPPORTED;
        }

        return PORT_OK;

    case MQTT_ROUTE_CMD_CONFIG:
        return mqtt_config_handle(payload, len);

    case MQTT_ROUTE_CMD_FEED_MODE:
        return mqtt_feed_mode_handle(payload, len);

    case MQTT_ROUTE_CMD_FEED_OVERFILL:
        return mqtt_feed_overfill_handle(payload, len);

    case MQTT_ROUTE_CMD_FEED_DAILY:
        return mqtt_feed_daily_handle(payload, len);

    case MQTT_ROUTE_CMD_POWER:
        return mqtt_power_handle(payload, len);

    case MQTT_ROUTE_CMD_DISPLAY:
        return mqtt_device_handle_display(payload, len);

    case MQTT_ROUTE_CMD_CHILD_LOCK:
        return mqtt_device_handle_child_lock(payload, len);

    case MQTT_ROUTE_CMD_FEED_PORTION:
        return mqtt_device_handle_portion(payload, len);

    case MQTT_ROUTE_CMD_CALIBRATE:
        if (body == NULL || len == 0u) {
            return PORT_ERR_INVALID_ARG;
        }
        if (dispense_is_active()) {
            return PORT_ERR_BUSY;
        }
        {
            char action[8];

            if (!mqtt_json_find_string(body, len, "action", action, sizeof(action))) {
                return PORT_ERR_INVALID_ARG;
            }
            if (strcmp(action, "zero") == 0 || strcmp(action, "span") == 0) {
                port_err_t err;

                /* The scale may be idle / not booted: the UART path needs an
                 * explicit `weigh power on` first. Do the same here. */
                err = weigh_cli_run_power_on();
                if (err == PORT_OK) {
                    err = (action[0] == 'z') ? weigh_cli_run_cal_zero()
                                             : weigh_cli_run_cal_span();
                }
                app_log_info("weigh", "cal %s via cmd: %s (err=%d)", action,
                             weigh_cli_cal_status_name(weigh_cli_run_cal_status()),
                             (int)err);
                return err;
            }
        }
        return PORT_ERR_INVALID_ARG;

    case MQTT_ROUTE_CMD_SCHEDULE_SET:
    case MQTT_ROUTE_CMD_SCHEDULE_DELETE:
    case MQTT_ROUTE_CMD_SCHEDULE_TOGGLE:
    case MQTT_ROUTE_CMD_SCHEDULE_SKIP:
    case MQTT_ROUTE_CMD_SCHEDULE_ENABLE:
    case MQTT_ROUTE_CMD_SCHEDULE_TODAY:
        if (body == NULL || len == 0u) {
            return PORT_ERR_INVALID_ARG;
        }

        if (!schedule_cmd_apply_json(route, body, len)) {
            return PORT_ERR_INVALID_ARG;
        }

        mqtt_schedule_request_publish();
        return PORT_OK;

    default:
        (void)device_id;
        return PORT_ERR_NOT_SUPPORTED;
    }
}
