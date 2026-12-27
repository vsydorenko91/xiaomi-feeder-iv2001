/*
 * Display / child lock / portion / dispense progress over MQTT —
 * spec/30-processes/mqtt-protocol.md § Display, § Child lock, § Portion, § Dispense status
 *
 * State   .../settings         {"mode":"weight","brightness":4,
 *                               "child_lock":"OFF","portion_g":8}     retained
 *         .../dispense/status  {"state":"idle|motor|settle","target_g":8,
 *                               "dispensed_g":3.5,"batch":1}          retained
 * Command .../cmd/display      {"mode":"eaten_today"} and/or {"brightness":2}
 *         .../cmd/child_lock   ON / OFF
 *         .../cmd/feed/portion plain grams
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "app_log.h"
#include "device_config.h"
#include "feed_config.h"
#include "mqtt_device.h"
#include "mqtt_json.h"
#include "mqtt_outbox.h"
#include "mqtt_topics.h"
#include "port_err.h"

typedef struct {
    const char *suffix;
    char topic[96];
    char last[96];
    bool last_valid;
} pub_slot_t;

enum { SLOT_SETTINGS = 0, SLOT_PROGRESS, SLOT_COUNT };

/* One retained settings document keeps the MQTT connect burst small. */
static pub_slot_t s_slots[SLOT_COUNT] = {
    { "settings", "", "", false },
    { "dispense/status", "", "", false },
};

static mqtt_device_apply_fn s_apply;

static void slot_publish(pub_slot_t *slot, const char *payload)
{
    if (slot->topic[0] == '\0' || payload == NULL) {
        return;
    }
    if (slot->last_valid && strcmp(slot->last, payload) == 0) {
        return;
    }
    if (!mqtt_outbox_enqueue(slot->topic, payload, strlen(payload), 1, true)) {
        app_log_debug("mqtt", "device enqueue failed topic=%s", slot->topic);
        return;
    }
    (void)snprintf(slot->last, sizeof(slot->last), "%s", payload);
    slot->last_valid = true;
}

bool mqtt_device_format_display(char *buf, size_t len)
{
    int w = snprintf(buf, len,
                     "{\"mode\":\"%s\",\"brightness\":%u,\"child_lock\":\"%s\","
                     "\"portion_g\":%u}",
                     display_mode_name(device_config_display_mode_get()),
                     (unsigned)device_config_brightness_get(),
                     feed_config_child_lock_is_active() ? "ON" : "OFF",
                     (unsigned)device_config_portion_g_get());
    return w > 0 && (size_t)w < len;
}

bool mqtt_device_format_progress(const dispense_progress_t *p, char *buf, size_t len)
{
    int w;

    if (p == NULL || buf == NULL) {
        return false;
    }
    if (!p->active) {
        w = snprintf(buf, len, "{\"state\":\"idle\",\"target_g\":%u,\"dispensed_g\":%ld.%ld,\"batch\":%u}",
                     (unsigned)p->target_g,
                     (long)(p->dispensed_dg / 10), (long)labs(p->dispensed_dg % 10),
                     (unsigned)p->batch);
    } else {
        w = snprintf(buf, len, "{\"state\":\"%s\",\"target_g\":%u,\"dispensed_g\":%ld.%ld,\"batch\":%u}",
                     p->settling ? "settle" : "motor",
                     (unsigned)p->target_g,
                     (long)(p->dispensed_dg / 10), (long)labs(p->dispensed_dg % 10),
                     (unsigned)p->batch);
    }
    return w > 0 && (size_t)w < len;
}

void mqtt_device_set_device_id(const char *device_id)
{
    unsigned i;

    for (i = 0u; i < SLOT_COUNT; i++) {
        if (device_id == NULL || device_id[0] == '\0' ||
            mqtt_topic_format(s_slots[i].topic, sizeof(s_slots[i].topic), device_id,
                              s_slots[i].suffix) != PORT_OK) {
            s_slots[i].topic[0] = '\0';
        }
        s_slots[i].last_valid = false;
    }
}

void mqtt_device_set_apply_fn(mqtt_device_apply_fn fn)
{
    s_apply = fn;
}

void mqtt_device_publish_settings(void)
{
    char buf[96];

    if (mqtt_device_format_display(buf, sizeof(buf))) {
        slot_publish(&s_slots[SLOT_SETTINGS], buf);
    }
}

void mqtt_device_publish_progress(const dispense_progress_t *p)
{
    char buf[96];

    if (mqtt_device_format_progress(p, buf, sizeof(buf))) {
        slot_publish(&s_slots[SLOT_PROGRESS], buf);
    }
}

void mqtt_device_connect_snapshot(void)
{
    unsigned i;

    for (i = 0u; i < SLOT_COUNT; i++) {
        s_slots[i].last_valid = false;
    }
    mqtt_device_publish_settings();
}

void mqtt_device_on_outbox_reset(void)
{
    unsigned i;

    for (i = 0u; i < SLOT_COUNT; i++) {
        s_slots[i].last_valid = false;
    }
}

static bool parse_on_off(const char *body, size_t len, bool *out)
{
    char buf[8];
    size_t n = len < sizeof(buf) - 1u ? len : sizeof(buf) - 1u;

    memcpy(buf, body, n);
    buf[n] = '\0';
    while (n > 0u && (buf[n - 1u] == ' ' || buf[n - 1u] == '\n' || buf[n - 1u] == '\r')) {
        buf[--n] = '\0';
    }
    if (strcmp(buf, "ON") == 0 || strcmp(buf, "on") == 0 || strcmp(buf, "true") == 0) {
        *out = true;
        return true;
    }
    if (strcmp(buf, "OFF") == 0 || strcmp(buf, "off") == 0 || strcmp(buf, "false") == 0) {
        *out = false;
        return true;
    }
    return false;
}

port_err_t mqtt_device_handle_display(const void *payload, size_t len)
{
    const char *body = payload;
    char mode_s[16];
    unsigned level = 0u;
    bool any = false;

    if (body == NULL || len == 0u) {
        return PORT_ERR_INVALID_ARG;
    }
    if (mqtt_json_find_string(body, len, "mode", mode_s, sizeof(mode_s))) {
        display_mode_t mode;

        if (!display_mode_parse(mode_s, &mode)) {
            return PORT_ERR_INVALID_ARG;
        }
        if (!device_config_display_mode_set(mode)) {
            return PORT_ERR_IO;
        }
        any = true;
    }
    if (mqtt_json_find_uint(body, len, "brightness", &level)) {
        if (level > 255u || !device_config_brightness_set((uint8_t)level)) {
            return PORT_ERR_INVALID_ARG;
        }
        any = true;
    }
    if (!any) {
        return PORT_ERR_INVALID_ARG;
    }
    if (s_apply != NULL) {
        s_apply();
    }
    mqtt_device_publish_settings();
    return PORT_OK;
}

port_err_t mqtt_device_handle_child_lock(const void *payload, size_t len)
{
    bool on = false;

    if (payload == NULL || len == 0u || !parse_on_off(payload, len, &on)) {
        return PORT_ERR_INVALID_ARG;
    }
    if (!feed_config_child_lock_set(on)) {
        return PORT_ERR_IO;
    }
    if (s_apply != NULL) {
        s_apply();
    }
    mqtt_device_publish_settings();
    return PORT_OK;
}

port_err_t mqtt_device_handle_portion(const void *payload, size_t len)
{
    char buf[8];
    char *end = NULL;
    unsigned long v;
    size_t n;

    if (payload == NULL || len == 0u || len >= sizeof(buf)) {
        return PORT_ERR_INVALID_ARG;
    }
    n = len;
    memcpy(buf, payload, n);
    buf[n] = '\0';
    v = strtoul(buf, &end, 10);
    if (end == buf || v > 255u || !device_config_portion_g_set((uint8_t)v)) {
        return PORT_ERR_INVALID_ARG;
    }
    mqtt_device_publish_settings();
    return PORT_OK;
}

void mqtt_device_test_reset(void)
{
    mqtt_device_set_device_id(NULL);
    s_apply = NULL;
}
