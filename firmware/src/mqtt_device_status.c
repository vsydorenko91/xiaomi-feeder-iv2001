/*
 * Device status for Home Assistant — clock source and health counters
 * (spec/30-processes/mqtt-protocol.md § Device status)
 *
 * .../time_source  ntp | ha | rtc | none        (retained, on change)
 * .../health       {"feeds_ok":..,"feeds_failed":..,"jams":..,"mqtt_lost":..,
 *                   "boots":..,"stalls":..,"uptime_s":..}   (retained, 10 min / on change)
 */

#include "mqtt_device_status.h"

#include <stdio.h>
#include <string.h>

#include "feed_history.h"
#include "mqtt_outbox.h"
#include "mqtt_topics.h"
#include "time_sync.h"

#define DEVICE_STATUS_HEALTH_MS  (10u * 60u * 1000u)

static char s_time_topic[96];
static char s_health_topic[96];
static char s_last_time[8];
static char s_last_health[160];
static uint32_t s_health_ms;
static bool s_health_sent;

void mqtt_device_status_set_device_id(const char *device_id)
{
    if (device_id == NULL || device_id[0] == '\0' ||
        mqtt_topic_format(s_time_topic, sizeof(s_time_topic), device_id, "time_source") != PORT_OK ||
        mqtt_topic_format(s_health_topic, sizeof(s_health_topic), device_id, "health") != PORT_OK) {
        s_time_topic[0] = '\0';
        s_health_topic[0] = '\0';
    }
}

int mqtt_device_status_format_health(char *buf, size_t len, uint32_t uptime_s)
{
    int n = snprintf(buf, len,
                     "{\"feeds_ok\":%lu,\"feeds_failed\":%lu,\"jams\":%lu,\"mqtt_lost\":%lu,"
                     "\"boots\":%lu,\"stalls\":%lu,\"uptime_s\":%lu}",
                     (unsigned long)feed_counter_get(FEED_COUNTER_OK),
                     (unsigned long)feed_counter_get(FEED_COUNTER_FAILED),
                     (unsigned long)feed_counter_get(FEED_COUNTER_JAMS),
                     (unsigned long)feed_counter_get(FEED_COUNTER_MQTT_LOST),
                     (unsigned long)feed_counter_get(FEED_COUNTER_BOOTS),
                     (unsigned long)feed_counter_get(FEED_COUNTER_STALLS),
                     (unsigned long)uptime_s);

    return (n < 0 || (size_t)n >= len) ? -1 : n;
}

void mqtt_device_status_poll(uint32_t now_ms, bool force)
{
    const char *src = time_sync_source_wire();
    char health[160];
    char counters[160];

    if (s_time_topic[0] == '\0' || !mqtt_outbox_is_accepting()) {
        return;
    }
    if (force || strcmp(src, s_last_time) != 0) {
        if (mqtt_outbox_enqueue(s_time_topic, src, strlen(src), 1, true)) {
            (void)snprintf(s_last_time, sizeof(s_last_time), "%s", src);
        }
    }
    /* Compare counters without the uptime so a change publishes at once. */
    if (mqtt_device_status_format_health(counters, sizeof(counters), 0u) < 0 ||
        mqtt_device_status_format_health(health, sizeof(health), now_ms / 1000u) < 0) {
        return;
    }
    if (force || !s_health_sent || strcmp(counters, s_last_health) != 0 ||
        (uint32_t)(now_ms - s_health_ms) >= DEVICE_STATUS_HEALTH_MS) {
        if (mqtt_outbox_enqueue(s_health_topic, health, strlen(health), 0, true)) {
            (void)snprintf(s_last_health, sizeof(s_last_health), "%s", counters);
            s_health_ms = now_ms;
            s_health_sent = true;
        }
    }
}

void mqtt_device_status_test_reset(void)
{
    s_time_topic[0] = '\0';
    s_health_topic[0] = '\0';
    s_last_time[0] = '\0';
    s_last_health[0] = '\0';
    s_health_ms = 0u;
    s_health_sent = false;
}
