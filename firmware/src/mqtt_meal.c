/*
 * Meal events — spec/30-processes/feed-meals.md
 *
 * Event .../meal  (not retained)
 *       {"event_type":"meal","grams":6,"duration_s":95}
 */

#include <stdio.h>
#include <string.h>

#include "app_log.h"
#include "mqtt_meal.h"
#include "mqtt_outbox.h"
#include "mqtt_topics.h"
#include "port_err.h"

static char s_topic[96];

void mqtt_meal_set_device_id(const char *device_id)
{
    if (device_id == NULL || device_id[0] == '\0' ||
        mqtt_topic_format(s_topic, sizeof(s_topic), device_id, "meal") != PORT_OK) {
        s_topic[0] = '\0';
    }
}

bool mqtt_meal_format(const feed_meal_t *m, char *buf, size_t len)
{
    int written;

    if (m == NULL || buf == NULL || len == 0u) {
        return false;
    }
    written = snprintf(buf, len,
                       "{\"event_type\":\"meal\",\"grams\":%u,\"duration_s\":%lu}",
                       (unsigned)m->grams, (unsigned long)m->duration_s);
    return written > 0 && (size_t)written < len;
}

bool mqtt_meal_publish(const feed_meal_t *m)
{
    char payload[96];

    if (m == NULL) {
        return false;
    }
    app_log_info("feed", "meal %u g in %lu s", (unsigned)m->grams,
                 (unsigned long)m->duration_s);
    if (s_topic[0] == '\0' || !mqtt_meal_format(m, payload, sizeof(payload))) {
        return false;
    }
    return mqtt_outbox_enqueue(s_topic, payload, strlen(payload), 1, false);
}

void mqtt_meal_test_reset(void)
{
    s_topic[0] = '\0';
}
