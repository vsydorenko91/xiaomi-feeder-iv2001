/*
 * Home Assistant MQTT discovery — spec/30-processes/mqtt-protocol.md
 */

#include <stdio.h>
#include <string.h>

#include "app_log.h"
#include "mqtt_ha_discovery.h"
#include "mqtt_outbox.h"
#include "mqtt_topics.h"
#include "port_err.h"

typedef struct {
    const char *component;
    const char *object_id;
    int (*format_config)(char *buf, size_t len, const char *device_id);
} mqtt_ha_entity_t;

static int mqtt_ha_format_device_suffix(char *buf,
                                        size_t len,
                                        const char *device_id)
{
    int written;

    if (buf == NULL || len == 0 || device_id == NULL || device_id[0] == '\0') {
        return -1;
    }

    written = snprintf(buf,
                       len,
                       "\"device\":{\"identifiers\":[\"petfeeder_%s\"],"
                       "\"name\":\"Pet Feeder %s\","
                       "\"manufacturer\":\"%s\","
                       "\"model\":\"%s\"}",
                       device_id,
                       device_id,
                       MQTT_HA_MANUFACTURER,
                       MQTT_HA_MODEL);
    if (written < 0 || (size_t)written >= len) {
        return -1;
    }

    return written;
}

int mqtt_ha_format_dispense_button_config(char *buf,
                                          size_t len,
                                          const char *device_id)
{
    char cmd_topic[96];
    char connection_topic[96];
    char device_block[192];
    int written;

    if (buf == NULL || len == 0 || device_id == NULL || device_id[0] == '\0') {
        return -1;
    }

    if (mqtt_topic_format(cmd_topic, sizeof(cmd_topic), device_id, "cmd/dispense")
            != PORT_OK) {
        return -1;
    }
    if (mqtt_topic_format(connection_topic,
                          sizeof(connection_topic),
                          device_id,
                          "connection")
            != PORT_OK) {
        return -1;
    }
    if (mqtt_ha_format_device_suffix(device_block,
                                     sizeof(device_block),
                                     device_id)
            < 0) {
        return -1;
    }

    written = snprintf(buf,
                       len,
                       "{\"name\":\"Dispense\","
                       "\"unique_id\":\"petfeeder_%s_dispense\","
                       "\"command_topic\":\"%s\","
                       "\"payload_press\":\"{}\","
                       "\"availability_topic\":\"%s\","
                       "\"payload_available\":\"online\","
                       "\"payload_not_available\":\"offline\","
                       "%s}",
                       device_id,
                       cmd_topic,
                       connection_topic,
                       device_block);
    if (written < 0 || (size_t)written >= len) {
        return -1;
    }

    return written;
}

int mqtt_ha_format_bowl_error_config(char *buf, size_t len, const char *device_id)
{
    char state_topic[96];
    char connection_topic[96];
    char device_block[192];
    int written;

    if (buf == NULL || len == 0 || device_id == NULL || device_id[0] == '\0') {
        return -1;
    }

    if (mqtt_topic_format(state_topic, sizeof(state_topic), device_id, "state") != PORT_OK) {
        return -1;
    }
    if (mqtt_topic_format(connection_topic,
                          sizeof(connection_topic),
                          device_id,
                          "connection")
            != PORT_OK) {
        return -1;
    }
    if (mqtt_ha_format_device_suffix(device_block,
                                     sizeof(device_block),
                                     device_id)
            < 0) {
        return -1;
    }

    written = snprintf(buf,
                       len,
                       "{\"name\":\"Bowl error\","
                       "\"unique_id\":\"petfeeder_%s_bowl_error\","
                       "\"state_topic\":\"%s\","
                       "\"value_template\":\"{{ value_json.bowl_error }}\","
                       "\"payload_on\":true,"
                       "\"payload_off\":false,"
                       "\"device_class\":\"problem\","
                       "\"availability_topic\":\"%s\","
                       "\"payload_available\":\"online\","
                       "\"payload_not_available\":\"offline\","
                       "%s}",
                       device_id,
                       state_topic,
                       connection_topic,
                       device_block);
    if (written < 0 || (size_t)written >= len) {
        return -1;
    }

    return written;
}

int mqtt_ha_format_bowl_weight_config(char *buf, size_t len, const char *device_id)
{
    char bowl_weight_topic[96];
    char state_topic[96];
    char connection_topic[96];
    char device_block[192];
    int written;

    if (buf == NULL || len == 0 || device_id == NULL || device_id[0] == '\0') {
        return -1;
    }

    if (mqtt_topic_format(bowl_weight_topic,
                          sizeof(bowl_weight_topic),
                          device_id,
                          "bowl_weight")
            != PORT_OK) {
        return -1;
    }
    if (mqtt_topic_format(state_topic, sizeof(state_topic), device_id, "state") != PORT_OK) {
        return -1;
    }
    if (mqtt_topic_format(connection_topic,
                          sizeof(connection_topic),
                          device_id,
                          "connection")
            != PORT_OK) {
        return -1;
    }
    if (mqtt_ha_format_device_suffix(device_block,
                                     sizeof(device_block),
                                     device_id)
            < 0) {
        return -1;
    }

    written = snprintf(buf,
                       len,
                       "{\"name\":\"Bowl weight\","
                       "\"unique_id\":\"petfeeder_%s_bowl_weight\","
                       "\"state_topic\":\"%s\","
                       "\"unit_of_measurement\":\"g\","
                       "\"device_class\":\"weight\","
                       "\"state_class\":\"measurement\","
                       "\"availability\":["
                       "{\"topic\":\"%s\","
                       "\"payload_available\":\"online\","
                       "\"payload_not_available\":\"offline\"},"
                       "{\"topic\":\"%s\","
                       "\"value_template\":\"{{ value_json.bowl_error == false }}\","
                       "\"payload_available\":\"true\","
                       "\"payload_not_available\":\"false\"}"
                       "],"
                       "%s}",
                       device_id,
                       bowl_weight_topic,
                       connection_topic,
                       state_topic,
                       device_block);
    if (written < 0 || (size_t)written >= len) {
        return -1;
    }

    return written;
}

int mqtt_ha_format_battery_config(char *buf, size_t len, const char *device_id)
{
    char battery_topic[96];
    char connection_topic[96];
    char device_block[192];
    int written;

    if (buf == NULL || len == 0 || device_id == NULL || device_id[0] == '\0') {
        return -1;
    }

    if (mqtt_topic_format(battery_topic,
                          sizeof(battery_topic),
                          device_id,
                          "battery")
            != PORT_OK) {
        return -1;
    }
    if (mqtt_topic_format(connection_topic,
                          sizeof(connection_topic),
                          device_id,
                          "connection")
            != PORT_OK) {
        return -1;
    }
    if (mqtt_ha_format_device_suffix(device_block,
                                     sizeof(device_block),
                                     device_id)
            < 0) {
        return -1;
    }

    written = snprintf(buf,
                       len,
                       "{\"name\":\"Battery\","
                       "\"unique_id\":\"petfeeder_%s_battery\","
                       "\"state_topic\":\"%s\","
                       "\"unit_of_measurement\":\"%%\","
                       "\"device_class\":\"battery\","
                       "\"state_class\":\"measurement\","
                       "\"availability\":["
                       "{\"topic\":\"%s\","
                       "\"payload_available\":\"online\","
                       "\"payload_not_available\":\"offline\"},"
                       "{\"topic\":\"%s\","
                       "\"value_template\":\"{{ 'true' if value != 'unknown' else 'false' }}\","
                       "\"payload_available\":\"true\","
                       "\"payload_not_available\":\"false\"}"
                       "],"
                       "%s}",
                       device_id,
                       battery_topic,
                       connection_topic,
                       battery_topic,
                       device_block);
    if (written < 0 || (size_t)written >= len) {
        return -1;
    }

    return written;
}

int mqtt_ha_format_battery_voltage_config(char *buf, size_t len, const char *device_id)
{
    char voltage_topic[96];
    char connection_topic[96];
    char device_block[192];
    int written;

    if (buf == NULL || len == 0 || device_id == NULL || device_id[0] == '\0') {
        return -1;
    }

    if (mqtt_topic_format(voltage_topic,
                          sizeof(voltage_topic),
                          device_id,
                          "battery_voltage")
            != PORT_OK) {
        return -1;
    }
    if (mqtt_topic_format(connection_topic,
                          sizeof(connection_topic),
                          device_id,
                          "connection")
            != PORT_OK) {
        return -1;
    }
    if (mqtt_ha_format_device_suffix(device_block,
                                     sizeof(device_block),
                                     device_id)
            < 0) {
        return -1;
    }

    written = snprintf(buf,
                       len,
                       "{\"name\":\"Battery pack voltage\","
                       "\"unique_id\":\"petfeeder_%s_battery_voltage\","
                       "\"state_topic\":\"%s\","
                       "\"unit_of_measurement\":\"mV\","
                       "\"device_class\":\"voltage\","
                       "\"state_class\":\"measurement\","
                       "\"entity_category\":\"diagnostic\","
                       "\"enabled_by_default\":false,"
                       "\"availability_topic\":\"%s\","
                       "\"payload_available\":\"online\","
                       "\"payload_not_available\":\"offline\","
                       "%s}",
                       device_id,
                       voltage_topic,
                       connection_topic,
                       device_block);
    if (written < 0 || (size_t)written >= len) {
        return -1;
    }

    return written;
}

int mqtt_ha_format_mains_config(char *buf, size_t len, const char *device_id)
{
    char mains_topic[96];
    char connection_topic[96];
    char device_block[192];
    int written;

    if (buf == NULL || len == 0 || device_id == NULL || device_id[0] == '\0') {
        return -1;
    }

    if (mqtt_topic_format(mains_topic, sizeof(mains_topic), device_id, "mains")
            != PORT_OK) {
        return -1;
    }
    if (mqtt_topic_format(connection_topic,
                          sizeof(connection_topic),
                          device_id,
                          "connection")
            != PORT_OK) {
        return -1;
    }
    if (mqtt_ha_format_device_suffix(device_block,
                                     sizeof(device_block),
                                     device_id)
            < 0) {
        return -1;
    }

    written = snprintf(buf,
                       len,
                       "{\"name\":\"Mains connected\","
                       "\"unique_id\":\"petfeeder_%s_mains\","
                       "\"state_topic\":\"%s\","
                       "\"payload_on\":\"ON\","
                       "\"payload_off\":\"OFF\","
                       "\"device_class\":\"power\","
                       "\"availability_topic\":\"%s\","
                       "\"payload_available\":\"online\","
                       "\"payload_not_available\":\"offline\","
                       "%s}",
                       device_id,
                       mains_topic,
                       connection_topic,
                       device_block);
    if (written < 0 || (size_t)written >= len) {
        return -1;
    }

    return written;
}

int mqtt_ha_format_hopper_level_config(char *buf, size_t len, const char *device_id)
{
    char hopper_topic[96];
    char connection_topic[96];
    char device_block[192];
    int written;

    if (buf == NULL || len == 0 || device_id == NULL || device_id[0] == '\0') {
        return -1;
    }

    if (mqtt_topic_format(hopper_topic, sizeof(hopper_topic), device_id, "hopper")
            != PORT_OK) {
        return -1;
    }
    if (mqtt_topic_format(connection_topic,
                          sizeof(connection_topic),
                          device_id,
                          "connection")
            != PORT_OK) {
        return -1;
    }
    if (mqtt_ha_format_device_suffix(device_block,
                                     sizeof(device_block),
                                     device_id)
            < 0) {
        return -1;
    }

    written = snprintf(buf,
                       len,
                       "{\"name\":\"Hopper level\","
                       "\"unique_id\":\"petfeeder_%s_hopper_level\","
                       "\"state_topic\":\"%s\","
                       "\"device_class\":\"enum\","
                       "\"options\":[\"normal\",\"low\",\"empty\"],"
                       "\"availability_topic\":\"%s\","
                       "\"payload_available\":\"online\","
                       "\"payload_not_available\":\"offline\","
                       "%s}",
                       device_id,
                       hopper_topic,
                       connection_topic,
                       device_block);
    if (written < 0 || (size_t)written >= len) {
        return -1;
    }

    return written;
}

int mqtt_ha_format_dispense_completed_config(char *buf,
                                             size_t len,
                                             const char *device_id)
{
    char event_topic[96];
    char connection_topic[96];
    char device_block[192];
    int written;

    if (buf == NULL || len == 0 || device_id == NULL || device_id[0] == '\0') {
        return -1;
    }

    if (mqtt_topic_format(event_topic,
                          sizeof(event_topic),
                          device_id,
                          "dispense/event")
            != PORT_OK) {
        return -1;
    }
    if (mqtt_topic_format(connection_topic,
                          sizeof(connection_topic),
                          device_id,
                          "connection")
            != PORT_OK) {
        return -1;
    }
    if (mqtt_ha_format_device_suffix(device_block,
                                     sizeof(device_block),
                                     device_id)
            < 0) {
        return -1;
    }

    written = snprintf(buf,
                       len,
                       "{\"name\":\"Dispense completed\","
                       "\"unique_id\":\"petfeeder_%s_dispense_completed\","
                       "\"state_topic\":\"%s\","
                       "\"event_types\":[\"success\",\"underfill\",\"stuck\",\"empty_hopper\",\"aborted\"],"
                       "\"availability_topic\":\"%s\","
                       "\"payload_available\":\"online\","
                       "\"payload_not_available\":\"offline\","
                       "%s}",
                       device_id,
                       event_topic,
                       connection_topic,
                       device_block);
    if (written < 0 || (size_t)written >= len) {
        return -1;
    }

    return written;
}

int mqtt_ha_format_device_timezone_config(char *buf, size_t len, const char *device_id)
{
    char timezone_topic[96];
    char connection_topic[96];
    char device_block[192];
    int written;

    if (buf == NULL || len == 0 || device_id == NULL || device_id[0] == '\0') {
        return -1;
    }

    if (mqtt_topic_format(timezone_topic,
                          sizeof(timezone_topic),
                          device_id,
                          "timezone")
            != PORT_OK) {
        return -1;
    }
    if (mqtt_topic_format(connection_topic,
                          sizeof(connection_topic),
                          device_id,
                          "connection")
            != PORT_OK) {
        return -1;
    }
    if (mqtt_ha_format_device_suffix(device_block,
                                     sizeof(device_block),
                                     device_id)
            < 0) {
        return -1;
    }

    written = snprintf(buf,
                       len,
                       "{\"name\":\"Device timezone\","
                       "\"unique_id\":\"petfeeder_%s_device_timezone\","
                       "\"state_topic\":\"%s\","
                       "\"entity_category\":\"diagnostic\","
                       "\"availability_topic\":\"%s\","
                       "\"payload_available\":\"online\","
                       "\"payload_not_available\":\"offline\","
                       "%s}",
                       device_id,
                       timezone_topic,
                       connection_topic,
                       device_block);
    if (written < 0 || (size_t)written >= len) {
        return -1;
    }

    return written;
}

int mqtt_ha_format_feeding_schedule_config(char *buf, size_t len, const char *device_id)
{
    char schedule_topic[96];
    char schedule_cmd_topic[96];
    char connection_topic[96];
    char device_block[192];
    int written;

    if (buf == NULL || len == 0 || device_id == NULL || device_id[0] == '\0') {
        return -1;
    }

    if (mqtt_topic_format(schedule_topic,
                          sizeof(schedule_topic),
                          device_id,
                          "schedule/state")
            != PORT_OK) {
        return -1;
    }
    if (mqtt_topic_format(schedule_cmd_topic,
                          sizeof(schedule_cmd_topic),
                          device_id,
                          "cmd/schedule/enable")
            != PORT_OK) {
        return -1;
    }
    if (mqtt_topic_format(connection_topic,
                          sizeof(connection_topic),
                          device_id,
                          "connection")
            != PORT_OK) {
        return -1;
    }
    if (mqtt_ha_format_device_suffix(device_block,
                                     sizeof(device_block),
                                     device_id)
            < 0) {
        return -1;
    }

    written = snprintf(buf,
                       len,
                       "{\"name\":\"Feeding schedule\","
                       "\"unique_id\":\"petfeeder_%s_feeding_schedule\","
                       "\"state_topic\":\"%s\","
                       "\"value_template\":\"{{ 'ON' if value_json.enabled else 'OFF' }}\","
                       "\"state_on\":\"ON\","
                       "\"state_off\":\"OFF\","
                       "\"command_topic\":\"%s\","
                       "\"payload_on\":\"{\\\"enabled\\\": true}\","
                       "\"payload_off\":\"{\\\"enabled\\\": false}\","
                       "\"json_attributes_topic\":\"%s\","
                       "\"json_attributes_template\":\"{{ value_json | tojson }}\","
                       "\"force_update\":true,"
                       "\"optimistic\":false,"
                       "\"entity_category\":\"config\","
                       "\"availability_topic\":\"%s\","
                       "\"payload_available\":\"online\","
                       "\"payload_not_available\":\"offline\","
                       "%s}",
                       device_id,
                       schedule_topic,
                       schedule_cmd_topic,
                       schedule_topic,
                       connection_topic,
                       device_block);
    if (written < 0 || (size_t)written >= len) {
        return -1;
    }

    return written;
}

int mqtt_ha_format_weight_compensation_config(char *buf, size_t len, const char *device_id)
{
    char feed_mode_topic[96];
    char feed_mode_cmd_topic[96];
    char connection_topic[96];
    char device_block[192];
    int written;

    if (buf == NULL || len == 0 || device_id == NULL || device_id[0] == '\0') {
        return -1;
    }

    if (mqtt_topic_format(feed_mode_topic,
                          sizeof(feed_mode_topic),
                          device_id,
                          "feed/mode")
            != PORT_OK) {
        return -1;
    }
    if (mqtt_topic_format(feed_mode_cmd_topic,
                          sizeof(feed_mode_cmd_topic),
                          device_id,
                          "cmd/feed/mode")
            != PORT_OK) {
        return -1;
    }
    if (mqtt_topic_format(connection_topic,
                          sizeof(connection_topic),
                          device_id,
                          "connection")
            != PORT_OK) {
        return -1;
    }
    if (mqtt_ha_format_device_suffix(device_block,
                                     sizeof(device_block),
                                     device_id)
            < 0) {
        return -1;
    }

    written = snprintf(buf,
                       len,
                       "{\"name\":\"Weight compensation\","
                       "\"unique_id\":\"petfeeder_%s_weight_compensation\","
                       "\"state_topic\":\"%s\","
                       "\"value_template\":\"{{ 'ON' if value == 'compensated' else 'OFF' }}\","
                       "\"state_on\":\"ON\","
                       "\"state_off\":\"OFF\","
                       "\"command_topic\":\"%s\","
                       "\"payload_on\":\"compensated\","
                       "\"payload_off\":\"open_loop\","
                       "\"optimistic\":false,"
                       "\"entity_category\":\"config\","
                       "\"availability_topic\":\"%s\","
                       "\"payload_available\":\"online\","
                       "\"payload_not_available\":\"offline\","
                       "%s}",
                       device_id,
                       feed_mode_topic,
                       feed_mode_cmd_topic,
                       connection_topic,
                       device_block);
    if (written < 0 || (size_t)written >= len) {
        return -1;
    }

    return written;
}

int mqtt_ha_format_overfill_protection_config(char *buf, size_t len, const char *device_id)
{
    char state_topic[96];
    char cmd_topic[96];
    char connection_topic[96];
    char device_block[192];
    int written;

    if (buf == NULL || len == 0 || device_id == NULL || device_id[0] == '\0') {
        return -1;
    }

    if (mqtt_topic_format(state_topic, sizeof(state_topic), device_id, "feed/overfill")
            != PORT_OK) {
        return -1;
    }
    if (mqtt_topic_format(cmd_topic, sizeof(cmd_topic), device_id, "cmd/feed/overfill")
            != PORT_OK) {
        return -1;
    }
    if (mqtt_topic_format(connection_topic,
                          sizeof(connection_topic),
                          device_id,
                          "connection")
            != PORT_OK) {
        return -1;
    }
    if (mqtt_ha_format_device_suffix(device_block, sizeof(device_block), device_id) < 0) {
        return -1;
    }

    written = snprintf(buf,
                       len,
                       "{\"name\":\"Overfill protection\","
                       "\"unique_id\":\"petfeeder_%s_overfill_protection\","
                       "\"state_topic\":\"%s\","
                       "\"value_template\":\"{{ 'ON' if value_json.enabled else 'OFF' }}\","
                       "\"state_on\":\"ON\","
                       "\"state_off\":\"OFF\","
                       "\"command_topic\":\"%s\","
                       "\"payload_on\":\"{\\\"enabled\\\": true}\","
                       "\"payload_off\":\"{\\\"enabled\\\": false}\","
                       "\"optimistic\":false,"
                       "\"entity_category\":\"config\","
                       "\"availability_topic\":\"%s\","
                       "\"payload_available\":\"online\","
                       "\"payload_not_available\":\"offline\","
                       "%s}",
                       device_id,
                       state_topic,
                       cmd_topic,
                       connection_topic,
                       device_block);
    if (written < 0 || (size_t)written >= len) {
        return -1;
    }

    return written;
}

int mqtt_ha_format_overfill_threshold_g_config(char *buf, size_t len, const char *device_id)
{
    char state_topic[96];
    char cmd_topic[96];
    char connection_topic[96];
    char device_block[192];
    int written;

    if (buf == NULL || len == 0 || device_id == NULL || device_id[0] == '\0') {
        return -1;
    }

    if (mqtt_topic_format(state_topic, sizeof(state_topic), device_id, "feed/overfill")
            != PORT_OK) {
        return -1;
    }
    if (mqtt_topic_format(cmd_topic, sizeof(cmd_topic), device_id, "cmd/feed/overfill")
            != PORT_OK) {
        return -1;
    }
    if (mqtt_topic_format(connection_topic,
                          sizeof(connection_topic),
                          device_id,
                          "connection")
            != PORT_OK) {
        return -1;
    }
    if (mqtt_ha_format_device_suffix(device_block, sizeof(device_block), device_id) < 0) {
        return -1;
    }

    written = snprintf(buf,
                       len,
                       "{\"name\":\"Overfill threshold\","
                       "\"unique_id\":\"petfeeder_%s_overfill_threshold_g\","
                       "\"state_topic\":\"%s\","
                       "\"value_template\":\"{{ value_json.threshold_g }}\","
                       "\"command_topic\":\"%s\","
                       "\"command_template\":\"{\\\"threshold_g\\\": {{ value }}}\","
                       "\"min\":5,"
                       "\"max\":100,"
                       "\"step\":1,"
                       "\"unit_of_measurement\":\"g\","
                       "\"mode\":\"box\","
                       "\"optimistic\":false,"
                       "\"entity_category\":\"config\","
                       "\"availability_topic\":\"%s\","
                       "\"payload_available\":\"online\","
                       "\"payload_not_available\":\"offline\","
                       "%s}",
                       device_id,
                       state_topic,
                       cmd_topic,
                       connection_topic,
                       device_block);
    if (written < 0 || (size_t)written >= len) {
        return -1;
    }

    return written;
}

static int mqtt_ha_format_topics(const char *device_id,
                                 const char *state_suffix,
                                 char *state_topic,
                                 const char *cmd_suffix,
                                 char *cmd_topic,
                                 char *connection_topic,
                                 char *device_block)
{
    if (state_suffix != NULL &&
        mqtt_topic_format(state_topic, 96, device_id, state_suffix) != PORT_OK) {
        return -1;
    }
    if (cmd_suffix != NULL &&
        mqtt_topic_format(cmd_topic, 96, device_id, cmd_suffix) != PORT_OK) {
        return -1;
    }
    if (mqtt_topic_format(connection_topic, 96, device_id, "connection") != PORT_OK) {
        return -1;
    }
    if (mqtt_ha_format_device_suffix(device_block, 192, device_id) < 0) {
        return -1;
    }
    return 0;
}

int mqtt_ha_format_daily_norm_config(char *buf, size_t len, const char *device_id)
{
    char state_topic[96];
    char cmd_topic[96];
    char connection_topic[96];
    char device_block[192];
    int written;

    if (buf == NULL || len == 0 || device_id == NULL || device_id[0] == '\0') {
        return -1;
    }
    if (mqtt_ha_format_topics(device_id, "feed/daily", state_topic, "cmd/feed/daily",
                              cmd_topic, connection_topic, device_block) < 0) {
        return -1;
    }

    written = snprintf(buf,
                       len,
                       "{\"name\":\"Daily norm\","
                       "\"unique_id\":\"petfeeder_%s_daily_norm\","
                       "\"icon\":\"mdi:scale-balance\","
                       "\"state_topic\":\"%s\","
                       "\"value_template\":\"{{ 'ON' if value_json.enabled else 'OFF' }}\","
                       "\"state_on\":\"ON\","
                       "\"state_off\":\"OFF\","
                       "\"command_topic\":\"%s\","
                       "\"payload_on\":\"{\\\"enabled\\\": true}\","
                       "\"payload_off\":\"{\\\"enabled\\\": false}\","
                       "\"optimistic\":false,"
                       "\"entity_category\":\"config\","
                       "\"availability_topic\":\"%s\","
                       "\"payload_available\":\"online\","
                       "\"payload_not_available\":\"offline\","
                       "%s}",
                       device_id, state_topic, cmd_topic, connection_topic, device_block);
    if (written < 0 || (size_t)written >= len) {
        return -1;
    }
    return written;
}

static int mqtt_ha_format_daily_sensor(char *buf,
                                       size_t len,
                                       const char *device_id,
                                       const char *name,
                                       const char *object_id,
                                       const char *field,
                                       const char *icon,
                                       const char *state_class)
{
    char state_topic[96];
    char cmd_topic[96];
    char connection_topic[96];
    char device_block[192];
    int written;

    if (buf == NULL || len == 0 || device_id == NULL || device_id[0] == '\0') {
        return -1;
    }
    if (mqtt_ha_format_topics(device_id, "feed/daily", state_topic, NULL,
                              cmd_topic, connection_topic, device_block) < 0) {
        return -1;
    }

    written = snprintf(buf,
                       len,
                       "{\"name\":\"%s\","
                       "\"unique_id\":\"petfeeder_%s_%s\","
                       "\"icon\":\"%s\","
                       "\"state_topic\":\"%s\","
                       "\"value_template\":\"{{ value_json.%s }}\","
                       "\"unit_of_measurement\":\"g\","
                       "\"device_class\":\"weight\","
                       "\"state_class\":\"%s\","
                       "\"availability_topic\":\"%s\","
                       "\"payload_available\":\"online\","
                       "\"payload_not_available\":\"offline\","
                       "%s}",
                       name, device_id, object_id, icon, state_topic, field,
                       state_class, connection_topic, device_block);
    if (written < 0 || (size_t)written >= len) {
        return -1;
    }
    return written;
}

int mqtt_ha_format_eaten_today_config(char *buf, size_t len, const char *device_id)
{
    return mqtt_ha_format_daily_sensor(buf, len, device_id, "Eaten today", "eaten_today",
                                       "eaten_g", "mdi:food-drumstick", "total_increasing");
}

int mqtt_ha_format_dispensed_today_config(char *buf, size_t len, const char *device_id)
{
    return mqtt_ha_format_daily_sensor(buf, len, device_id, "Dispensed today",
                                       "dispensed_today", "dispensed_g", "mdi:tray-arrow-down",
                                       "total_increasing");
}

int mqtt_ha_format_leftover_config(char *buf, size_t len, const char *device_id)
{
    return mqtt_ha_format_daily_sensor(buf, len, device_id, "Leftover from yesterday",
                                       "leftover", "leftover_g", "mdi:bowl-mix", "measurement");
}

int mqtt_ha_format_daily_norm_g_config(char *buf, size_t len, const char *device_id)
{
    return mqtt_ha_format_daily_sensor(buf, len, device_id, "Daily norm planned",
                                       "daily_norm_g", "norm_g", "mdi:calendar-check",
                                       "measurement");
}

int mqtt_ha_format_remaining_today_config(char *buf, size_t len, const char *device_id)
{
    return mqtt_ha_format_daily_sensor(buf, len, device_id, "Remaining today",
                                       "remaining_today", "remaining_g", "mdi:timer-sand",
                                       "measurement");
}

static int mqtt_ha_format_cal_button(char *buf,
                                     size_t len,
                                     const char *device_id,
                                     const char *name,
                                     const char *object_id,
                                     const char *action)
{
    char state_topic[96];
    char cmd_topic[96];
    char connection_topic[96];
    char device_block[192];
    int written;

    if (buf == NULL || len == 0 || device_id == NULL || device_id[0] == '\0') {
        return -1;
    }
    if (mqtt_ha_format_topics(device_id, NULL, state_topic, "cmd/calibrate",
                              cmd_topic, connection_topic, device_block) < 0) {
        return -1;
    }

    written = snprintf(buf,
                       len,
                       "{\"name\":\"%s\","
                       "\"unique_id\":\"petfeeder_%s_%s\","
                       "\"icon\":\"mdi:scale\","
                       "\"command_topic\":\"%s\","
                       "\"payload_press\":\"{\\\"action\\\": \\\"%s\\\"}\","
                       "\"entity_category\":\"config\","
                       "\"availability_topic\":\"%s\","
                       "\"payload_available\":\"online\","
                       "\"payload_not_available\":\"offline\","
                       "%s}",
                       name, device_id, object_id, cmd_topic, action,
                       connection_topic, device_block);
    if (written < 0 || (size_t)written >= len) {
        return -1;
    }
    return written;
}

int mqtt_ha_format_cal_zero_config(char *buf, size_t len, const char *device_id)
{
    return mqtt_ha_format_cal_button(buf, len, device_id, "Calibrate zero (no bowl)",
                                     "calibrate_zero", "zero");
}

int mqtt_ha_format_cal_span_config(char *buf, size_t len, const char *device_id)
{
    return mqtt_ha_format_cal_button(buf, len, device_id, "Calibrate span (empty bowl)",
                                     "calibrate_span", "span");
}

int mqtt_ha_format_battery_low_config(char *buf, size_t len, const char *device_id)
{
    char state_topic[96];
    char cmd_topic[96];
    char connection_topic[96];
    char device_block[192];
    int written;

    if (buf == NULL || len == 0 || device_id == NULL || device_id[0] == '\0') {
        return -1;
    }
    if (mqtt_ha_format_topics(device_id, "power", state_topic, NULL,
                              cmd_topic, connection_topic, device_block) < 0) {
        return -1;
    }

    written = snprintf(buf, len,
                       "{\"name\":\"Battery low\","
                       "\"unique_id\":\"petfeeder_%s_battery_low\","
                       "\"device_class\":\"battery\","
                       "\"state_topic\":\"%s\","
                       "\"value_template\":\"{{ 'ON' if value_json.level != 'normal' else 'OFF' }}\","
                       "\"json_attributes_topic\":\"%s\","
                       "\"availability_topic\":\"%s\","
                       "\"payload_available\":\"online\","
                       "\"payload_not_available\":\"offline\","
                       "%s}",
                       device_id, state_topic, state_topic, connection_topic, device_block);
    if (written < 0 || (size_t)written >= len) {
        return -1;
    }
    return written;
}

static int mqtt_ha_format_power_select(char *buf, size_t len, const char *device_id,
                                       const char *name, const char *field,
                                       const char *icon, const char *options)
{
    char state_topic[96];
    char cmd_topic[96];
    char connection_topic[96];
    char device_block[192];
    int written;

    if (buf == NULL || len == 0 || device_id == NULL || device_id[0] == '\0') {
        return -1;
    }
    if (mqtt_ha_format_topics(device_id, "power", state_topic, "cmd/power",
                              cmd_topic, connection_topic, device_block) < 0) {
        return -1;
    }

    written = snprintf(buf, len,
                       "{\"name\":\"%s\","
                       "\"unique_id\":\"petfeeder_%s_%s\","
                       "\"icon\":\"%s\","
                       "\"entity_category\":\"config\","
                       "\"state_topic\":\"%s\","
                       "\"value_template\":\"{{ value_json.%s }}\","
                       "\"command_topic\":\"%s\","
                       "\"command_template\":\"{\\\"%s\\\": \\\"{{ value }}\\\"}\","
                       "\"options\":[%s],"
                       "\"availability_topic\":\"%s\","
                       "\"payload_available\":\"online\","
                       "\"payload_not_available\":\"offline\","
                       "%s}",
                       name, device_id, field, icon, state_topic, field, cmd_topic,
                       field, options, connection_topic, device_block);
    if (written < 0 || (size_t)written >= len) {
        return -1;
    }
    return written;
}

int mqtt_ha_format_battery_type_config(char *buf, size_t len, const char *device_id)
{
    return mqtt_ha_format_power_select(buf, len, device_id, "Battery type", "battery_type",
                                       "mdi:battery-unknown",
                                       "\"alkaline\",\"nimh\",\"lithium\"");
}

int mqtt_ha_format_battery_wifi_config(char *buf, size_t len, const char *device_id)
{
    return mqtt_ha_format_power_select(buf, len, device_id, "Wi-Fi on battery", "battery_wifi",
                                       "mdi:wifi-cog",
                                       "\"scheduled\",\"on\",\"off\"");
}

int mqtt_ha_format_meal_event_config(char *buf, size_t len, const char *device_id)
{
    char state_topic[96];
    char cmd_topic[96];
    char connection_topic[96];
    char device_block[192];
    int written;

    if (buf == NULL || len == 0 || device_id == NULL || device_id[0] == '\0') {
        return -1;
    }
    if (mqtt_ha_format_topics(device_id, "meal", state_topic, NULL,
                              cmd_topic, connection_topic, device_block) < 0) {
        return -1;
    }

    written = snprintf(buf, len,
                       "{\"name\":\"Meal\","
                       "\"unique_id\":\"petfeeder_%s_meal\","
                       "\"icon\":\"mdi:food-drumstick\","
                       "\"state_topic\":\"%s\","
                       "\"event_types\":[\"meal\"],"
                       "\"availability_topic\":\"%s\","
                       "\"payload_available\":\"online\","
                       "\"payload_not_available\":\"offline\","
                       "%s}",
                       device_id, state_topic, connection_topic, device_block);
    if (written < 0 || (size_t)written >= len) {
        return -1;
    }
    return written;
}

int mqtt_ha_format_meals_today_config(char *buf, size_t len, const char *device_id)
{
    char state_topic[96];
    char cmd_topic[96];
    char connection_topic[96];
    char device_block[192];
    int written;

    if (buf == NULL || len == 0 || device_id == NULL || device_id[0] == '\0') {
        return -1;
    }
    if (mqtt_ha_format_topics(device_id, "feed/daily", state_topic, NULL,
                              cmd_topic, connection_topic, device_block) < 0) {
        return -1;
    }

    written = snprintf(buf, len,
                       "{\"name\":\"Meals today\","
                       "\"unique_id\":\"petfeeder_%s_meals_today\","
                       "\"icon\":\"mdi:counter\","
                       "\"state_topic\":\"%s\","
                       "\"value_template\":\"{{ value_json.meals | default(0) }}\","
                       "\"state_class\":\"total_increasing\","
                       "\"availability_topic\":\"%s\","
                       "\"payload_available\":\"online\","
                       "\"payload_not_available\":\"offline\","
                       "%s}",
                       device_id, state_topic, connection_topic, device_block);
    if (written < 0 || (size_t)written >= len) {
        return -1;
    }
    return written;
}

static int mqtt_ha_format_generic(char *buf, size_t len, const char *device_id,
                                  const char *state_suffix, const char *cmd_suffix,
                                  const char *fmt_body)
{
    char state_topic[96];
    char cmd_topic[96];
    char connection_topic[96];
    char device_block[192];
    int written;

    if (buf == NULL || len == 0 || device_id == NULL || device_id[0] == '\0') {
        return -1;
    }
    if (mqtt_ha_format_topics(device_id, state_suffix, state_topic, cmd_suffix,
                              cmd_topic, connection_topic, device_block) < 0) {
        return -1;
    }
    /* fmt_body args: device id, state topic, command topic (state topic if none) */
    written = snprintf(buf, len, fmt_body, device_id, state_topic,
                       cmd_suffix != NULL ? cmd_topic : state_topic);
    if (written < 0 || (size_t)written >= len) {
        return -1;
    }
    written += snprintf(buf + written, len - (size_t)written,
                        "\"availability_topic\":\"%s\","
                        "\"payload_available\":\"online\","
                        "\"payload_not_available\":\"offline\","
                        "%s}", connection_topic, device_block);
    if (written < 0 || (size_t)written >= len) {
        return -1;
    }
    return written;
}

int mqtt_ha_format_display_mode_config(char *buf, size_t len, const char *device_id)
{
    return mqtt_ha_format_generic(buf, len, device_id, "settings", "cmd/display",
        "{\"name\":\"Display mode\",\"unique_id\":\"petfeeder_%s_display_mode\","
        "\"icon\":\"mdi:monitor\",\"entity_category\":\"config\","
        "\"state_topic\":\"%s\",\"value_template\":\"{{ value_json.mode }}\","
        "\"command_topic\":\"%s\","
        "\"command_template\":\"{\\\"mode\\\": \\\"{{ value }}\\\"}\","
        "\"options\":[\"weight\",\"eaten_today\",\"off\"],");
}

int mqtt_ha_format_display_brightness_config(char *buf, size_t len, const char *device_id)
{
    return mqtt_ha_format_generic(buf, len, device_id, "settings", "cmd/display",
        "{\"name\":\"Display brightness\",\"unique_id\":\"petfeeder_%s_display_brightness\","
        "\"icon\":\"mdi:brightness-6\",\"entity_category\":\"config\","
        "\"state_topic\":\"%s\",\"value_template\":\"{{ value_json.brightness }}\","
        "\"command_topic\":\"%s\","
        "\"command_template\":\"{\\\"brightness\\\": {{ value | int }}}\","
        "\"min\":1,\"max\":4,\"step\":1,\"mode\":\"slider\",");
}

int mqtt_ha_format_child_lock_config(char *buf, size_t len, const char *device_id)
{
    return mqtt_ha_format_generic(buf, len, device_id, "settings", "cmd/child_lock",
        "{\"name\":\"Child lock\",\"unique_id\":\"petfeeder_%s_child_lock\","
        "\"icon\":\"mdi:lock\",\"entity_category\":\"config\","
        "\"state_topic\":\"%s\",\"value_template\":\"{{ value_json.child_lock }}\","
        "\"command_topic\":\"%s\",\"payload_on\":\"ON\",\"payload_off\":\"OFF\","
        "\"state_on\":\"ON\",\"state_off\":\"OFF\",");
}

int mqtt_ha_format_portion_config(char *buf, size_t len, const char *device_id)
{
    return mqtt_ha_format_generic(buf, len, device_id, "settings", "cmd/feed/portion",
        "{\"name\":\"Feed button portion\",\"unique_id\":\"petfeeder_%s_portion_g\","
        "\"icon\":\"mdi:silverware-fork-knife\",\"entity_category\":\"config\","
        "\"state_topic\":\"%s\",\"value_template\":\"{{ value_json.portion_g }}\","
        "\"command_topic\":\"%s\",\"command_template\":\"{{ value | int }}\","
        "\"min\":0,\"max\":150,\"step\":1,\"mode\":\"box\","
        "\"unit_of_measurement\":\"g\",");
}

int mqtt_ha_format_dispense_progress_config(char *buf, size_t len, const char *device_id)
{
    return mqtt_ha_format_generic(buf, len, device_id, "dispense/status", NULL,
        "{\"name\":\"Dispense progress\",\"unique_id\":\"petfeeder_%s_dispense_progress\","
        "\"icon\":\"mdi:progress-download\","
        "\"state_topic\":\"%s\",\"value_template\":\"{{ value_json.dispensed_g }}\","
        "\"json_attributes_topic\":\"%s\","
        "\"unit_of_measurement\":\"g\",\"device_class\":\"weight\",");
}

static const mqtt_ha_entity_t s_ha_entities[] = {
    {
        .component = "button",
        .object_id = "dispense",
        .format_config = mqtt_ha_format_dispense_button_config,
    },
    {
        .component = "binary_sensor",
        .object_id = "bowl_error",
        .format_config = mqtt_ha_format_bowl_error_config,
    },
    {
        .component = "sensor",
        .object_id = "bowl_weight",
        .format_config = mqtt_ha_format_bowl_weight_config,
    },
    {
        .component = "sensor",
        .object_id = "battery",
        .format_config = mqtt_ha_format_battery_config,
    },
    {
        .component = "sensor",
        .object_id = "battery_voltage",
        .format_config = mqtt_ha_format_battery_voltage_config,
    },
    {
        .component = "binary_sensor",
        .object_id = "mains",
        .format_config = mqtt_ha_format_mains_config,
    },
    {
        .component = "sensor",
        .object_id = "hopper_level",
        .format_config = mqtt_ha_format_hopper_level_config,
    },
    {
        .component = "sensor",
        .object_id = "device_timezone",
        .format_config = mqtt_ha_format_device_timezone_config,
    },
    {
        .component = "switch",
        .object_id = "feeding_schedule",
        .format_config = mqtt_ha_format_feeding_schedule_config,
    },
    {
        .component = "event",
        .object_id = "dispense_completed",
        .format_config = mqtt_ha_format_dispense_completed_config,
    },
    {
        .component = "switch",
        .object_id = "weight_compensation",
        .format_config = mqtt_ha_format_weight_compensation_config,
    },
    {
        .component = "switch",
        .object_id = "overfill_protection",
        .format_config = mqtt_ha_format_overfill_protection_config,
    },
    {
        .component = "number",
        .object_id = "overfill_threshold_g",
        .format_config = mqtt_ha_format_overfill_threshold_g_config,
    },
    {
        .component = "switch",
        .object_id = "daily_norm",
        .format_config = mqtt_ha_format_daily_norm_config,
    },
    {
        .component = "sensor",
        .object_id = "eaten_today",
        .format_config = mqtt_ha_format_eaten_today_config,
    },
    {
        .component = "sensor",
        .object_id = "dispensed_today",
        .format_config = mqtt_ha_format_dispensed_today_config,
    },
    {
        .component = "sensor",
        .object_id = "leftover",
        .format_config = mqtt_ha_format_leftover_config,
    },
    {
        .component = "sensor",
        .object_id = "daily_norm_g",
        .format_config = mqtt_ha_format_daily_norm_g_config,
    },
    {
        .component = "sensor",
        .object_id = "remaining_today",
        .format_config = mqtt_ha_format_remaining_today_config,
    },
    {
        .component = "button",
        .object_id = "calibrate_zero",
        .format_config = mqtt_ha_format_cal_zero_config,
    },
    {
        .component = "button",
        .object_id = "calibrate_span",
        .format_config = mqtt_ha_format_cal_span_config,
    },
    {
        .component = "binary_sensor",
        .object_id = "battery_low",
        .format_config = mqtt_ha_format_battery_low_config,
    },
    {
        .component = "select",
        .object_id = "battery_type",
        .format_config = mqtt_ha_format_battery_type_config,
    },
    {
        .component = "select",
        .object_id = "battery_wifi",
        .format_config = mqtt_ha_format_battery_wifi_config,
    },
    {
        .component = "event",
        .object_id = "meal",
        .format_config = mqtt_ha_format_meal_event_config,
    },
    {
        .component = "sensor",
        .object_id = "meals_today",
        .format_config = mqtt_ha_format_meals_today_config,
    },
    { .component = "select", .object_id = "display_mode",
      .format_config = mqtt_ha_format_display_mode_config },
    { .component = "number", .object_id = "display_brightness",
      .format_config = mqtt_ha_format_display_brightness_config },
    { .component = "switch", .object_id = "child_lock",
      .format_config = mqtt_ha_format_child_lock_config },
    { .component = "number", .object_id = "portion_g",
      .format_config = mqtt_ha_format_portion_config },
    { .component = "sensor", .object_id = "dispense_progress",
      .format_config = mqtt_ha_format_dispense_progress_config },
};

static bool mqtt_ha_enqueue_entity(const mqtt_ha_entity_t *entity,
                                   const char *device_id)
{
    char topic[128];
    char payload[MQTT_OUTBOX_MAX_PAYLOAD];
    int written;

    if (entity == NULL || device_id == NULL || device_id[0] == '\0') {
        return false;
    }

    written = snprintf(topic,
                       sizeof(topic),
                       "homeassistant/%s/petfeeder_%s/%s/config",
                       entity->component,
                       device_id,
                       entity->object_id);
    if (written < 0 || (size_t)written >= sizeof(topic)) {
        return false;
    }

    written = entity->format_config(payload, sizeof(payload), device_id);
    if (written < 0) {
        return false;
    }

    if (!mqtt_outbox_enqueue(topic, payload, (size_t)written, 1, true)) {
        app_log_debug("mqtt", "ha discovery enqueue failed topic=%s", topic);
        return false;
    }

    return true;
}

#define MQTT_HA_DISCOVERY_OUTBOX_HEADROOM 16u

static char s_disc_device_id[48];
static volatile size_t s_disc_next;
static volatile bool s_disc_active;

void mqtt_ha_discovery_schedule(const char *device_id)
{
    if (device_id == NULL || device_id[0] == '\0') {
        return;
    }

    (void)snprintf(s_disc_device_id, sizeof(s_disc_device_id), "%s", device_id);
    s_disc_next = 0u;
    s_disc_active = true;
    mqtt_ha_discovery_pump();
}

void mqtt_ha_discovery_pump(void)
{
    const size_t count = sizeof(s_ha_entities) / sizeof(s_ha_entities[0]);

    while (s_disc_active && s_disc_next < count &&
           mqtt_outbox_pending() < MQTT_HA_DISCOVERY_OUTBOX_HEADROOM) {
        if (!mqtt_ha_enqueue_entity(&s_ha_entities[s_disc_next], s_disc_device_id)) {
            return;
        }
        s_disc_next++;
    }

    if (s_disc_next >= count) {
        s_disc_active = false;
    }
}
