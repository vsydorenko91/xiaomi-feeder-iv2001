/*
 * Power policy MQTT publisher — spec/30-processes/power-state-machine.md § Battery policy
 *
 * State   .../power      retained JSON
 *         {"level":"normal","battery_type":"alkaline",
 *          "battery_wifi":"scheduled","display":true}
 * Command .../cmd/power  {"battery_type":"nimh"} and/or {"battery_wifi":"on"}
 */

#include <stdio.h>
#include <string.h>

#include "app_log.h"
#include "battery_monitor.h"
#include "mqtt_json.h"
#include "mqtt_outbox.h"
#include "mqtt_power.h"
#include "mqtt_topics.h"
#include "port_err.h"
#include "power_config.h"

static char s_topic[96];
static char s_last_payload[128];
static bool s_last_payload_valid;
static power_level_t s_level;
static bool s_display_on = true;

static const char *level_name(power_level_t level)
{
    switch (level) {
    case POWER_LEVEL_LOW:
        return "low";
    case POWER_LEVEL_CRITICAL:
        return "critical";
    case POWER_LEVEL_NORMAL:
    default:
        return "normal";
    }
}

bool mqtt_power_format_snapshot(char *buf, size_t len)
{
    int written;

    if (buf == NULL || len == 0u) {
        return false;
    }

    written = snprintf(buf, len,
                       "{\"level\":\"%s\",\"battery_type\":\"%s\","
                       "\"battery_wifi\":\"%s\",\"display\":%s}",
                       level_name(s_level),
                       battery_chem_name(power_config_chemistry_get()),
                       power_batt_wifi_name(power_config_batt_wifi_get()),
                       s_display_on ? "true" : "false");
    return written > 0 && (size_t)written < len;
}

void mqtt_power_publish_snapshot(void)
{
    char payload[128];

    if (s_topic[0] == '\0' || !mqtt_power_format_snapshot(payload, sizeof(payload))) {
        return;
    }
    if (s_last_payload_valid && strcmp(s_last_payload, payload) == 0) {
        return;
    }
    if (!mqtt_outbox_enqueue(s_topic, payload, strlen(payload), 1, true)) {
        app_log_debug("mqtt", "power enqueue failed topic=%s", s_topic);
        return;
    }
    (void)snprintf(s_last_payload, sizeof(s_last_payload), "%s", payload);
    s_last_payload_valid = true;
}

void mqtt_power_set_device_id(const char *device_id)
{
    if (device_id == NULL || device_id[0] == '\0' ||
        mqtt_topic_format(s_topic, sizeof(s_topic), device_id, "power") != PORT_OK) {
        s_topic[0] = '\0';
    }
}

void mqtt_power_connect_snapshot(void)
{
    s_last_payload_valid = false;
    mqtt_power_publish_snapshot();
}

void mqtt_power_on_outbox_reset(void)
{
    s_last_payload_valid = false;
}

void mqtt_power_sync(power_level_t level, bool display_on)
{
    if (level != s_level) {
        app_log_info("power", "battery level %s", level_name(level));
    }
    s_level = level;
    s_display_on = display_on;
    mqtt_power_publish_snapshot();
}

port_err_t mqtt_power_handle(const void *payload, size_t len)
{
    const char *body = payload;
    char value[16];
    bool any = false;

    if (body == NULL || len == 0u) {
        return PORT_ERR_INVALID_ARG;
    }

    if (mqtt_json_find_string(body, len, "battery_type", value, sizeof(value))) {
        battery_chemistry_t chem;

        if (!battery_chem_parse(value, &chem)) {
            return PORT_ERR_INVALID_ARG;
        }
        if (!power_config_chemistry_set(chem)) {
            return PORT_ERR_IO;
        }
        battery_monitor_force_sample();
        any = true;
    }

    if (mqtt_json_find_string(body, len, "battery_wifi", value, sizeof(value))) {
        power_batt_wifi_t mode;

        if (!power_batt_wifi_parse(value, &mode)) {
            return PORT_ERR_INVALID_ARG;
        }
        if (!power_config_batt_wifi_set(mode)) {
            return PORT_ERR_IO;
        }
        any = true;
    }

    if (!any) {
        return PORT_ERR_INVALID_ARG;
    }

    mqtt_power_publish_snapshot();
    return PORT_OK;
}

void mqtt_power_test_reset(void)
{
    s_topic[0] = '\0';
    s_last_payload[0] = '\0';
    s_last_payload_valid = false;
    s_level = POWER_LEVEL_NORMAL;
    s_display_on = true;
}
