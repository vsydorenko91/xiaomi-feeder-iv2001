/*
 * Persisted power settings — spec/30-processes/config-store.md (group "power")
 */

#ifndef POWER_CONFIG_H
#define POWER_CONFIG_H

#include <stdbool.h>

#include "battery_pct.h"
#include "power_policy.h"

battery_chemistry_t power_config_chemistry_get(void);
bool power_config_chemistry_set(battery_chemistry_t chem);

power_batt_wifi_t power_config_batt_wifi_get(void);
bool power_config_batt_wifi_set(power_batt_wifi_t mode);

#endif /* POWER_CONFIG_H */
