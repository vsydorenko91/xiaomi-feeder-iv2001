/*
 * Persisted display + portion settings — spec/30-processes/config-store.md
 */

#ifndef DEVICE_CONFIG_H
#define DEVICE_CONFIG_H

#include <stdbool.h>
#include <stdint.h>

typedef enum {
    DISPLAY_MODE_WEIGHT = 0,   /* bowl weight (default) */
    DISPLAY_MODE_EATEN,        /* grams eaten today */
    DISPLAY_MODE_OFF,          /* dark; any button lights it for 30 s */
    DISPLAY_MODE_COUNT
} display_mode_t;

#define DEVICE_BRIGHTNESS_MIN      1u
#define DEVICE_BRIGHTNESS_MAX      4u
#define DEVICE_BRIGHTNESS_DEFAULT  4u

#define DEVICE_PORTION_G_MIN  5u
#define DEVICE_PORTION_G_MAX  150u

display_mode_t device_config_display_mode_get(void);
bool device_config_display_mode_set(display_mode_t mode);
uint8_t device_config_brightness_get(void);
bool device_config_brightness_set(uint8_t level);

/* 0 = legacy "one motor portion"; otherwise grams for button / HA feed. */
uint8_t device_config_portion_g_get(void);
bool device_config_portion_g_set(uint8_t grams);

const char *display_mode_name(display_mode_t mode);
bool display_mode_parse(const char *s, display_mode_t *out);

#endif /* DEVICE_CONFIG_H */
