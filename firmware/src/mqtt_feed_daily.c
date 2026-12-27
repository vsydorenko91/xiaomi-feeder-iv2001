/*
 * Daily norm MQTT publisher — spec/30-processes/feed-daily.md
 *
 * State  .../feed/daily      retained JSON
 *        {"enabled":true,"norm_g":50,"leftover_g":15,"dispensed_g":20,
 *         "eaten_g":28,"remaining_g":15}
 * Command .../cmd/feed/daily {"enabled":true}
 */

#include <stdio.h>
#include <string.h>

#include "app_log.h"
#include "feed_bowl.h"
#include "feed_config.h"
#include "feed_daily.h"
#include "feed_meals.h"
#include "mqtt_feed_daily.h"
#include "mqtt_json.h"
#include "mqtt_outbox.h"
#include "mqtt_topics.h"
#include "port_err.h"

static char s_topic[96];
static char s_last_payload[200];
static bool s_last_payload_valid;

bool mqtt_feed_daily_format_snapshot(char *buf, size_t len)
{
    uint32_t norm = feed_daily_norm_today_g();
    uint32_t offered = (uint32_t)feed_daily_leftover_g() + (uint32_t)feed_daily_dispensed_g();
    uint32_t remaining = (norm > offered) ? (norm - offered) : 0u;
    int written;

    if (buf == NULL || len == 0u) {
        return false;
    }

    written = snprintf(buf,
                       len,
                       "{\"enabled\":%s,\"norm_g\":%lu,\"leftover_g\":%u,"
                       "\"dispensed_g\":%u,\"eaten_g\":%u,\"remaining_g\":%lu,"
                       "\"meals\":%u,\"meals_g\":%u}",
                       feed_config_daily_norm_enabled_get() ? "true" : "false",
                       (unsigned long)norm,
                       (unsigned)feed_daily_leftover_g(),
                       (unsigned)feed_daily_dispensed_g(),
                       (unsigned)feed_daily_eaten_g(),
                       (unsigned long)remaining,
                       (unsigned)feed_meals_today_count(),
                       (unsigned)feed_meals_today_g());
    if (written <= 0 || (size_t)written >= len) {
        return false;
    }

    return true;
}

static bool mqtt_feed_daily_publish(void)
{
    char payload[200];

    if (s_topic[0] == '\0') {
        return false;
    }

    if (!mqtt_feed_daily_format_snapshot(payload, sizeof(payload))) {
        return false;
    }

    if (s_last_payload_valid && strcmp(s_last_payload, payload) == 0) {
        return true;
    }

    if (!mqtt_outbox_enqueue(s_topic, payload, strlen(payload), 1, true)) {
        app_log_debug("mqtt", "feed daily enqueue failed topic=%s", s_topic);
        return false;
    }

    (void)snprintf(s_last_payload, sizeof(s_last_payload), "%s", payload);
    s_last_payload_valid = true;
    return true;
}

void mqtt_feed_daily_set_device_id(const char *device_id)
{
    if (device_id == NULL || device_id[0] == '\0') {
        s_topic[0] = '\0';
        return;
    }

    if (mqtt_topic_format(s_topic, sizeof(s_topic), device_id, "feed/daily") != PORT_OK) {
        s_topic[0] = '\0';
    }
}

void mqtt_feed_daily_publish_snapshot(void)
{
    (void)mqtt_feed_daily_publish();
}

void mqtt_feed_daily_connect_snapshot(void)
{
    s_last_payload_valid = false;
    mqtt_feed_daily_publish_snapshot();
}

port_err_t mqtt_feed_daily_handle(const void *payload, size_t len)
{
    bool enabled = false;

    if (payload == NULL || len == 0u) {
        return PORT_ERR_INVALID_ARG;
    }

    if (!mqtt_json_find_bool((const char *)payload, len, "enabled", &enabled)) {
        return PORT_ERR_INVALID_ARG;
    }

    if (feed_config_daily_norm_enabled_get() != enabled) {
        if (!feed_config_daily_norm_enabled_set(enabled)) {
            return PORT_ERR_IO;
        }
    }

    mqtt_feed_daily_publish_snapshot();
    return PORT_OK;
}

void mqtt_feed_daily_test_reset(void)
{
    s_topic[0] = '\0';
    s_last_payload[0] = '\0';
    s_last_payload_valid = false;
}
