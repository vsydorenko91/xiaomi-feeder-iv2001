/*
 * Persisted display + portion settings — spec/30-processes/config-store.md
 */

#include "device_config.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "config_keys.h"
#include "config_port.h"
#include "port_err.h"

static bool dc_read_uint(const char *group, const char *key, unsigned *out)
{
    const config_port_t *cfg = config_port_get();
    char buf[8];
    char *end = NULL;
    unsigned long v;

    if (cfg == NULL || cfg->read == NULL ||
        cfg->read(group, key, buf, sizeof(buf)) != PORT_OK) {
        return false;
    }
    v = strtoul(buf, &end, 10);
    if (end == buf || *end != '\0') {
        return false;
    }
    *out = (unsigned)v;
    return true;
}

static bool dc_write_uint(const char *group, const char *key, unsigned v)
{
    const config_port_t *cfg = config_port_get();
    char buf[8];

    if (cfg == NULL || cfg->write == NULL) {
        return false;
    }
    (void)snprintf(buf, sizeof(buf), "%u", v);
    return cfg->write(group, key, buf) == PORT_OK;
}

display_mode_t device_config_display_mode_get(void)
{
    unsigned v = 0u;

    if (!dc_read_uint(CONFIG_GROUP_DISPLAY, CONFIG_KEY_DISPLAY_MODE, &v) ||
        v >= (unsigned)DISPLAY_MODE_COUNT) {
        return DISPLAY_MODE_WEIGHT;
    }
    return (display_mode_t)v;
}

bool device_config_display_mode_set(display_mode_t mode)
{
    if ((unsigned)mode >= (unsigned)DISPLAY_MODE_COUNT) {
        return false;
    }
    return dc_write_uint(CONFIG_GROUP_DISPLAY, CONFIG_KEY_DISPLAY_MODE, (unsigned)mode);
}

uint8_t device_config_brightness_get(void)
{
    unsigned v = 0u;

    if (!dc_read_uint(CONFIG_GROUP_DISPLAY, CONFIG_KEY_DISPLAY_BRIGHTNESS, &v) ||
        v < DEVICE_BRIGHTNESS_MIN || v > DEVICE_BRIGHTNESS_MAX) {
        return DEVICE_BRIGHTNESS_DEFAULT;
    }
    return (uint8_t)v;
}

bool device_config_brightness_set(uint8_t level)
{
    if (level < DEVICE_BRIGHTNESS_MIN || level > DEVICE_BRIGHTNESS_MAX) {
        return false;
    }
    return dc_write_uint(CONFIG_GROUP_DISPLAY, CONFIG_KEY_DISPLAY_BRIGHTNESS, level);
}

uint8_t device_config_portion_g_get(void)
{
    unsigned v = 0u;

    if (!dc_read_uint(CONFIG_GROUP_FEED, CONFIG_KEY_FEED_PORTION_G, &v) ||
        v < DEVICE_PORTION_G_MIN || v > DEVICE_PORTION_G_MAX) {
        return 0u;
    }
    return (uint8_t)v;
}

bool device_config_portion_g_set(uint8_t grams)
{
    if (grams != 0u && (grams < DEVICE_PORTION_G_MIN || grams > DEVICE_PORTION_G_MAX)) {
        return false;
    }
    return dc_write_uint(CONFIG_GROUP_FEED, CONFIG_KEY_FEED_PORTION_G, grams);
}

static const char *const s_mode_names[DISPLAY_MODE_COUNT] = {
    "weight", "eaten_today", "off",
};

const char *display_mode_name(display_mode_t mode)
{
    if ((unsigned)mode >= (unsigned)DISPLAY_MODE_COUNT) {
        mode = DISPLAY_MODE_WEIGHT;
    }
    return s_mode_names[mode];
}

bool display_mode_parse(const char *s, display_mode_t *out)
{
    unsigned i;

    if (s == NULL || out == NULL) {
        return false;
    }
    for (i = 0u; i < (unsigned)DISPLAY_MODE_COUNT; i++) {
        if (strcmp(s, s_mode_names[i]) == 0) {
            *out = (display_mode_t)i;
            return true;
        }
    }
    return false;
}
