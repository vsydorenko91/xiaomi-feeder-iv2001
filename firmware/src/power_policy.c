/*
 * Battery power policy — spec/30-processes/power-state-machine.md § Battery policy
 */

#include "power_policy.h"

#include <stddef.h>
#include <string.h>

static uint32_t s_last_activity_ms;
static bool s_has_activity;

void power_policy_reset(void)
{
    s_last_activity_ms = 0u;
    s_has_activity = false;
}

void power_policy_note_activity(uint32_t now_ms)
{
    s_last_activity_ms = now_ms;
    s_has_activity = true;
}

static bool within_activity(uint32_t now_ms, uint32_t window_ms)
{
    return s_has_activity && (uint32_t)(now_ms - s_last_activity_ms) < window_ms;
}

power_level_t power_policy_level(bool on_battery, bool pct_known, uint8_t pct)
{
    if (!on_battery || !pct_known) {
        return POWER_LEVEL_NORMAL;
    }
    if (pct <= POWER_POLICY_CRITICAL_PCT) {
        return POWER_LEVEL_CRITICAL;
    }
    if (pct <= POWER_POLICY_LOW_PCT) {
        return POWER_LEVEL_LOW;
    }
    return POWER_LEVEL_NORMAL;
}

void power_policy_eval(const power_policy_in_t *in,
                       uint32_t now_ms,
                       power_policy_out_t *out)
{
    uint32_t disp_timeout;
    bool near_slot;

    if (in == NULL || out == NULL) {
        return;
    }

    out->level = power_policy_level(in->on_battery, in->pct_known, in->pct);

    if (in->sleeping) {
        out->display_on = false;
        out->wifi_wanted = false;
        return;
    }

    if (!in->on_battery) {
        out->display_on = !in->display_off_mode || in->dispensing || in->ota_active ||
                          within_activity(now_ms, POWER_POLICY_DISPLAY_TIMEOUT_MS);
        out->wifi_wanted = true;
        return;
    }

    disp_timeout = (out->level == POWER_LEVEL_CRITICAL)
                       ? POWER_POLICY_DISPLAY_TIMEOUT_CRIT_MS
                       : POWER_POLICY_DISPLAY_TIMEOUT_MS;
    out->display_on = in->dispensing || in->ota_active ||
                      within_activity(now_ms, disp_timeout);

    if (in->ota_active) {
        out->wifi_wanted = true;
        return;
    }

    near_slot = in->next_slot_known && in->next_slot_in_s >= 0 &&
                in->next_slot_in_s <= POWER_POLICY_WIFI_PRE_SLOT_S;

    if (out->level == POWER_LEVEL_CRITICAL) {
        /* Save every mA for the motor: radio only right after a button press. */
        out->wifi_wanted = within_activity(now_ms, POWER_POLICY_DISPLAY_TIMEOUT_MS * 2u);
        return;
    }

    switch (in->wifi_mode) {
    case POWER_BATT_WIFI_ON:
        out->wifi_wanted = true;
        break;
    case POWER_BATT_WIFI_OFF:
        out->wifi_wanted = within_activity(now_ms, POWER_POLICY_WIFI_ACTIVITY_MS);
        break;
    case POWER_BATT_WIFI_SCHEDULED:
    default:
        out->wifi_wanted = in->dispensing || near_slot ||
                           within_activity(now_ms, POWER_POLICY_WIFI_ACTIVITY_MS) ||
                           (now_ms % POWER_POLICY_WIFI_CHECKIN_PERIOD_MS) <
                               POWER_POLICY_WIFI_CHECKIN_WINDOW_MS;
        break;
    }
}

static const char *const s_wifi_names[POWER_BATT_WIFI_COUNT] = {
    "scheduled", "on", "off",
};

const char *power_batt_wifi_name(power_batt_wifi_t mode)
{
    if ((unsigned)mode >= POWER_BATT_WIFI_COUNT) {
        mode = POWER_BATT_WIFI_SCHEDULED;
    }
    return s_wifi_names[mode];
}

bool power_batt_wifi_parse(const char *s, power_batt_wifi_t *out)
{
    unsigned i;

    if (s == NULL || out == NULL) {
        return false;
    }
    for (i = 0u; i < (unsigned)POWER_BATT_WIFI_COUNT; i++) {
        if (strcmp(s, s_wifi_names[i]) == 0) {
            *out = (power_batt_wifi_t)i;
            return true;
        }
    }
    return false;
}
