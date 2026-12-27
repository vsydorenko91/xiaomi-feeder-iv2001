/*
 * App glue for the battery power policy and Wi-Fi supervision
 */

#ifndef APP_POWER_H
#define APP_POWER_H

#include <stdbool.h>
#include <stdint.h>

#include "power_policy.h"

void app_power_init(uint32_t now_ms);
void app_power_tick(uint32_t now_ms);
void app_power_note_activity(uint32_t now_ms);
/* Returns true when the display was blanked: that press only wakes it. */
bool app_power_wake_swallows_press(uint32_t now_ms);
void app_power_on_wifi_ready(void);
void app_power_on_wifi_failed(uint32_t now_ms);
power_level_t app_power_level(void);
void app_power_set_display_off_mode(bool off);
void app_power_on_ap_mode(void);
bool app_power_is_sleeping(void);
void app_power_sleep_enter(uint32_t now_ms);
void app_power_sleep_exit(uint32_t now_ms);
void app_power_test_reset(void);
void app_power_test_set_enabled(bool enabled);

#endif /* APP_POWER_H */
