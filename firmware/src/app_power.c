/*
 * App glue for the battery power policy and Wi-Fi supervision —
 * spec/30-processes/power-state-machine.md § Battery policy, wifi-lifecycle.md § Supervisor
 *
 * - Lights / blanks the display per power_policy (battery saver).
 * - Brings Wi-Fi up or down per policy on battery.
 * - Retries Wi-Fi with backoff whenever it is wanted but down (also on mains:
 *   a router that boots slower than the feeder must not leave it offline).
 */

#include "app_power.h"

#include <stddef.h>

#include "app_log.h"
#include "battery_monitor.h"
#include "config_port.h"
#include "dispense.h"
#include "display_presentation.h"
#include "feeder_runtime.h"
#include "mqtt_client.h"
#include "mqtt_power.h"
#include "power_config.h"
#include "power_policy.h"
#include "power_source_input.h"
#include "schedule.h"
#include "wifi_cred.h"
#include "wifi_port.h"
#include "wifi_sta.h"
#if WEB_UI_ENABLE
#include "web_ui.h"
#endif

#define APP_POWER_WIFI_RETRY_MIN_MS   30000u
#define APP_POWER_WIFI_RETRY_MAX_MS  300000u

static power_policy_out_t s_out = { true, true, POWER_LEVEL_NORMAL };
static bool s_wifi_up;
static bool s_wifi_off_by_policy;
static uint32_t s_wifi_retry_at_ms;
static uint32_t s_wifi_retry_ms = APP_POWER_WIFI_RETRY_MIN_MS;
static bool s_inited;
static bool s_display_off_mode;
static bool s_sleeping;
static bool s_ap_mode;
#ifdef HOST_TEST
/* Host app tests drive the loop on a fake battery source; keep the policy
 * inert there unless a test opts in. */
static bool s_enabled = false;
#else
static bool s_enabled = true;
#endif

void app_power_init(uint32_t now_ms)
{
    power_policy_reset();
    power_policy_note_activity(now_ms);
    s_wifi_up = false;
    s_wifi_off_by_policy = false;
    s_wifi_retry_at_ms = now_ms + APP_POWER_WIFI_RETRY_MAX_MS / 5u;
    s_wifi_retry_ms = APP_POWER_WIFI_RETRY_MIN_MS;
    s_inited = true;
}

void app_power_note_activity(uint32_t now_ms)
{
    power_policy_note_activity(now_ms);
    if (!s_enabled) {
        return;
    }
    if (display_presentation_is_blanked()) {
        (void)display_presentation_set_blanked(false);
        s_out.display_on = true;
    }
}

bool app_power_wake_swallows_press(uint32_t now_ms)
{
    bool was_blanked = display_presentation_is_blanked();

    app_power_note_activity(now_ms);
    return was_blanked;
}

void app_power_on_wifi_ready(void)
{
    s_wifi_up = true;
    s_wifi_retry_ms = APP_POWER_WIFI_RETRY_MIN_MS;
}

void app_power_on_wifi_failed(uint32_t now_ms)
{
    s_wifi_up = false;
    s_wifi_retry_at_ms = now_ms + s_wifi_retry_ms;
    app_log_info("wifi", "connect failed, retry in %lu s",
                 (unsigned long)(s_wifi_retry_ms / 1000u));
    s_wifi_retry_ms *= 2u;
    if (s_wifi_retry_ms > APP_POWER_WIFI_RETRY_MAX_MS) {
        s_wifi_retry_ms = APP_POWER_WIFI_RETRY_MAX_MS;
    }
}

static void app_power_build_input(power_policy_in_t *in)
{
    schedule_next_t next;
    uint8_t pct = 0u;

    in->on_battery = power_source_input_is_valid() &&
                     power_source_input_get() == POWER_SOURCE_BATTERY;
    in->pct_known = battery_monitor_last_pct(&pct);
    in->pct = pct;
    in->next_slot_known = schedule_compute_next(&next);
    in->next_slot_in_s = in->next_slot_known ? next.in_min * 60 : 0;
    in->dispensing = dispense_is_active();
    in->ota_active = feeder_runtime_ota_active();
    in->wifi_mode = power_config_batt_wifi_get();
    in->display_off_mode = s_display_off_mode;
    in->sleeping = s_sleeping;
}

static void app_power_wifi_supervise(uint32_t now_ms, bool dispensing)
{
    const wifi_port_t *wifi = wifi_port_get();
    bool linked;

    if (s_ap_mode || feeder_runtime_ota_active() ||
        !wifi_cred_is_stored(config_port_get())) {
        return;
    }
    if (wifi_sta_busy() != WIFI_STA_IDLE) {
        return;
    }

    linked = (wifi != NULL && wifi->is_connected != NULL) ? wifi->is_connected() : s_wifi_up;
    if (!linked && s_wifi_up) {
        app_log_info("wifi", "link lost");
        s_wifi_up = false;
        s_wifi_retry_at_ms = now_ms + APP_POWER_WIFI_RETRY_MIN_MS;
    }

    if (s_out.wifi_wanted) {
        if (!linked && (int32_t)(now_ms - s_wifi_retry_at_ms) >= 0) {
            app_log_info("wifi", s_wifi_off_by_policy ? "wake (power policy)" : "reconnect");
            s_wifi_off_by_policy = false;
            s_wifi_retry_at_ms = now_ms + s_wifi_retry_ms;
            (void)wifi_sta_request_connect();
        }
        return;
    }

    if (linked && !dispensing) {
        app_log_info("wifi", "sleep (power policy)");
        mqtt_client_stop();
#if WEB_UI_ENABLE
        web_ui_stop();
#endif
        s_wifi_off_by_policy = true;
        s_wifi_up = false;
        s_wifi_retry_at_ms = now_ms;  /* reconnect as soon as wanted again */
        (void)wifi_sta_request_disconnect();
    }
}

void app_power_tick(uint32_t now_ms)
{
    power_policy_in_t in;
    power_policy_out_t prev;

    if (!s_enabled) {
        return;
    }
    if (!s_inited) {
        app_power_init(now_ms);
    }

    prev = s_out;
    app_power_build_input(&in);
    power_policy_eval(&in, now_ms, &s_out);

    if (s_out.display_on != !display_presentation_is_blanked()) {
        (void)display_presentation_set_blanked(!s_out.display_on);
    }

    app_power_wifi_supervise(now_ms, in.dispensing);

    if (prev.level != s_out.level || prev.display_on != s_out.display_on) {
        mqtt_power_sync(s_out.level, s_out.display_on);
    }
}

void app_power_set_display_off_mode(bool off)
{
    s_display_off_mode = off;
}

void app_power_on_ap_mode(void)
{
    s_ap_mode = true;
}

bool app_power_is_sleeping(void)
{
    return s_sleeping;
}

void app_power_sleep_enter(uint32_t now_ms)
{
    (void)now_ms;
    if (s_sleeping) {
        return;
    }
    app_log_info("power", "sleep (rear button)");
    s_sleeping = true;
    (void)display_presentation_set_blanked(true);
    s_out.display_on = false;
}

void app_power_sleep_exit(uint32_t now_ms)
{
    if (!s_sleeping) {
        return;
    }
    app_log_info("power", "wake (rear button)");
    s_sleeping = false;
    s_wifi_retry_at_ms = now_ms;
    app_power_note_activity(now_ms);
    (void)display_presentation_set_blanked(false);
    s_out.display_on = true;
}

power_level_t app_power_level(void)
{
    return s_out.level;
}

void app_power_test_set_enabled(bool enabled)
{
    s_enabled = enabled;
}

void app_power_test_reset(void)
{
    s_out.display_on = true;
    s_out.wifi_wanted = true;
    s_out.level = POWER_LEVEL_NORMAL;
    s_inited = false;
    s_display_off_mode = false;
    s_sleeping = false;
    s_ap_mode = false;
}
