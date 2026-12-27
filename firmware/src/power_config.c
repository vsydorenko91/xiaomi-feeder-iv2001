/*
 * Persisted power settings — spec/30-processes/config-store.md (group "power")
 */

#include "power_config.h"

#include <stdio.h>
#include <stdlib.h>

#include "config_keys.h"
#include "config_port.h"
#include "port_err.h"

static bool power_config_read_uint(const char *key, unsigned *out)
{
    const config_port_t *cfg = config_port_get();
    char buf[8];
    char *end = NULL;
    unsigned long v;

    if (cfg == NULL || cfg->read == NULL) {
        return false;
    }
    if (cfg->read(CONFIG_GROUP_POWER, key, buf, sizeof(buf)) != PORT_OK) {
        return false;
    }
    v = strtoul(buf, &end, 10);
    if (end == buf || *end != '\0') {
        return false;
    }
    *out = (unsigned)v;
    return true;
}

static bool power_config_write_uint(const char *key, unsigned v)
{
    const config_port_t *cfg = config_port_get();
    char buf[8];

    if (cfg == NULL || cfg->write == NULL) {
        return false;
    }
    (void)snprintf(buf, sizeof(buf), "%u", v);
    return cfg->write(CONFIG_GROUP_POWER, key, buf) == PORT_OK;
}

battery_chemistry_t power_config_chemistry_get(void)
{
    unsigned v = 0u;

    if (!power_config_read_uint(CONFIG_KEY_POWER_BATT_CHEMISTRY, &v) ||
        v >= (unsigned)BATTERY_CHEM_COUNT) {
        return BATTERY_CHEM_AA_ALK_4S;
    }
    return (battery_chemistry_t)v;
}

bool power_config_chemistry_set(battery_chemistry_t chem)
{
    if ((unsigned)chem >= (unsigned)BATTERY_CHEM_COUNT) {
        return false;
    }
    return power_config_write_uint(CONFIG_KEY_POWER_BATT_CHEMISTRY, (unsigned)chem);
}

power_batt_wifi_t power_config_batt_wifi_get(void)
{
    unsigned v = 0u;

    if (!power_config_read_uint(CONFIG_KEY_POWER_BATTERY_WIFI, &v) ||
        v >= (unsigned)POWER_BATT_WIFI_COUNT) {
        return POWER_BATT_WIFI_SCHEDULED;
    }
    return (power_batt_wifi_t)v;
}

bool power_config_batt_wifi_set(power_batt_wifi_t mode)
{
    if ((unsigned)mode >= (unsigned)POWER_BATT_WIFI_COUNT) {
        return false;
    }
    return power_config_write_uint(CONFIG_KEY_POWER_BATTERY_WIFI, (unsigned)mode);
}
