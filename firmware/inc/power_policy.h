/*
 * Battery power policy — spec/30-processes/power-state-machine.md § Battery policy
 *
 * Pure decision logic: given power source, battery level, schedule and recent
 * user activity, decide whether the display should be lit and whether Wi-Fi
 * should be up. The app layer applies the result (display blank, Wi-Fi
 * connect / disconnect). Scheduled dispensing is never gated by this module.
 */

#ifndef POWER_POLICY_H
#define POWER_POLICY_H

#include <stdbool.h>
#include <stdint.h>

/* Display stays lit this long after the last activity while on battery. */
#define POWER_POLICY_DISPLAY_TIMEOUT_MS          30000u
#define POWER_POLICY_DISPLAY_TIMEOUT_CRIT_MS     10000u
/* Wi-Fi window around activity / dispense while on battery (scheduled mode). */
#define POWER_POLICY_WIFI_ACTIVITY_MS            180000u
/* Wi-Fi comes up this many seconds before a scheduled slot. */
#define POWER_POLICY_WIFI_PRE_SLOT_S             120
/* Hourly check-in so HA still sees battery state (scheduled mode). */
#define POWER_POLICY_WIFI_CHECKIN_PERIOD_MS      3600000u
#define POWER_POLICY_WIFI_CHECKIN_WINDOW_MS      180000u

#define POWER_POLICY_LOW_PCT       10u
#define POWER_POLICY_CRITICAL_PCT   5u

typedef enum {
    POWER_BATT_WIFI_SCHEDULED = 0,  /* default: Wi-Fi only around feeds / activity */
    POWER_BATT_WIFI_ON,             /* keep Wi-Fi up on battery */
    POWER_BATT_WIFI_OFF,            /* Wi-Fi only after a button press */
    POWER_BATT_WIFI_COUNT
} power_batt_wifi_t;

typedef enum {
    POWER_LEVEL_NORMAL = 0,
    POWER_LEVEL_LOW,
    POWER_LEVEL_CRITICAL,
} power_level_t;

typedef struct {
    bool on_battery;
    bool pct_known;
    uint8_t pct;
    bool next_slot_known;
    int32_t next_slot_in_s;     /* seconds until next scheduled slot */
    bool dispensing;
    bool ota_active;
    power_batt_wifi_t wifi_mode;
    bool display_off_mode;      /* user chose "off": dark unless activity, also on mains */
    bool sleeping;              /* rear button sleep: dark, radio off */
} power_policy_in_t;

typedef struct {
    bool display_on;
    bool wifi_wanted;
    power_level_t level;
} power_policy_out_t;

void power_policy_reset(void);
void power_policy_note_activity(uint32_t now_ms);
void power_policy_eval(const power_policy_in_t *in,
                       uint32_t now_ms,
                       power_policy_out_t *out);

power_level_t power_policy_level(bool on_battery, bool pct_known, uint8_t pct);

const char *power_batt_wifi_name(power_batt_wifi_t mode);
bool power_batt_wifi_parse(const char *s, power_batt_wifi_t *out);

#endif /* POWER_POLICY_H */
