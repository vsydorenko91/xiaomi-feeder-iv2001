/*
 * NTP sync state machine — spec/30-processes/time-sync.md
 */

#include "time_sync.h"

#include "app_log.h"
#include "mqtt_config.h"
#include "time_port.h"
#include "config_keys.h"
#include "config_port.h"

#include <stdio.h>
#include <stdlib.h>

#define TIME_SYNC_RESYNC_MS  (6u * 60u * 60u * 1000u)
#define TIME_SYNC_RETRY_MS   (60u * 1000u)
/* A clock before 2026-01-01 is the RTC power-on default, not a real time. */
#define TIME_SYNC_MIN_EPOCH  1767225600LL
/* Home Assistant time is ignored while a fresh NTP sync agrees with it. */
#define TIME_SYNC_EXT_TOLERANCE_S  120
/* The RTC is trusted at boot only close after the last known good time:
 * a software reboot or OTA keeps it running, a full power loss scrambles it. */
#define TIME_SYNC_RTC_MAX_GAP_S    (3 * 24 * 3600)
#define TIME_SYNC_SAVE_MS          (60u * 60u * 1000u)
#define TIME_SYNC_LAST_KEY         "last"

typedef enum {
    TIME_SYNC_STATE_UNKNOWN = 0,
    TIME_SYNC_STATE_SYNCING,
    TIME_SYNC_STATE_SYNCED,
} time_sync_state_t;

static time_sync_state_t s_state;
static bool s_wifi_ready;
static uint32_t s_last_success_ms;
static uint32_t s_next_retry_ms;
static bool s_ever_synced;
static time_sync_source_t s_source;
static uint32_t s_now_ms;      /* last poll tick, for cmd/time */
static uint32_t s_saved_ms;
static bool s_saved_once;

static bool time_sync_load_last(int64_t *out)
{
    const config_port_t *cfg = config_port_get();
    char buf[24];
    char *end = NULL;
    long long v;

    if (cfg == NULL || cfg->read == NULL ||
        cfg->read(CONFIG_GROUP_TIME, TIME_SYNC_LAST_KEY, buf, sizeof(buf)) != PORT_OK) {
        return false;
    }
    v = strtoll(buf, &end, 10);
    if (end == buf) {
        return false;
    }
    *out = (int64_t)v;
    return true;
}

/* Remember a good time now and then so the next boot can judge the RTC. */
static void time_sync_save_last(uint32_t now_ms, bool force)
{
    const config_port_t *cfg = config_port_get();
    int64_t epoch = 0;
    char buf[24];

    if (!force && s_saved_once && (uint32_t)(now_ms - s_saved_ms) < TIME_SYNC_SAVE_MS) {
        return;
    }
    if (cfg == NULL || cfg->write == NULL || !time_sync_is_valid() ||
        !time_sync_get_utc_epoch(&epoch)) {
        return;
    }
    (void)snprintf(buf, sizeof(buf), "%lld", (long long)epoch);
    (void)cfg->write(CONFIG_GROUP_TIME, TIME_SYNC_LAST_KEY, buf);
    s_saved_ms = now_ms;
    s_saved_once = true;
}

static void time_sync_on_success(int64_t epoch, uint32_t now_ms)
{
    (void)epoch;

    s_state = TIME_SYNC_STATE_SYNCED;
    s_ever_synced = true;
    s_source = TIME_SYNC_SOURCE_NTP;
    s_last_success_ms = now_ms;
    s_next_retry_ms = 0;
    time_sync_save_last(now_ms, true);
    mqtt_config_publish_snapshot();
}

static void time_sync_log_done(bool ok, int64_t epoch)
{
    if (ok) {
        app_log_info("time", "time sync ok utc=%lu", (unsigned long)epoch);
    } else {
        app_log_warn("time", "time sync failed");
    }
}

static void time_sync_on_finish(bool ok, int64_t epoch, uint32_t now_ms)
{
    if (ok) {
        time_sync_on_success(epoch, now_ms);
    } else if (s_ever_synced) {
        s_state = TIME_SYNC_STATE_SYNCED;
    } else {
        s_state = TIME_SYNC_STATE_UNKNOWN;
        s_next_retry_ms = now_ms + TIME_SYNC_RETRY_MS;
    }

    time_sync_log_done(ok, epoch);
}

static bool time_sync_start(void)
{
    const time_port_t *tp = time_port_get();

    if (tp == NULL || tp->request_sync == NULL) {
        return false;
    }

    if (tp->request_sync() != PORT_OK) {
        return false;
    }

    s_state = TIME_SYNC_STATE_SYNCING;
    return true;
}

void time_sync_init(void)
{
    s_ever_synced = false;
    const time_port_t *tp = time_port_get();

    s_state = TIME_SYNC_STATE_UNKNOWN;
    s_wifi_ready = false;
    s_last_success_ms = 0;
    s_next_retry_ms = 0;

    s_source = TIME_SYNC_SOURCE_NONE;
    s_now_ms = 0u;
    s_saved_ms = 0u;
    s_saved_once = false;

    if (tp != NULL && tp->init != NULL) {
        (void)tp->init();
    }

    /* The RTC keeps running across a reboot and on the battery pack. A clock
     * already past 2026 is good enough to keep the schedule going until NTP
     * or Home Assistant confirms it (no internet after a reboot). */
    {
        int64_t epoch = 0;

        int64_t last = 0;

        if (tp != NULL && tp->get_utc_epoch != NULL &&
            tp->get_utc_epoch(&epoch) == PORT_OK && epoch >= TIME_SYNC_MIN_EPOCH &&
            time_sync_load_last(&last) && epoch >= last &&
            epoch - last <= TIME_SYNC_RTC_MAX_GAP_S) {
            s_state = TIME_SYNC_STATE_SYNCED;
            s_ever_synced = true;
            s_source = TIME_SYNC_SOURCE_RTC;
            app_log_info("time", "clock kept from RTC utc=%lu", (unsigned long)epoch);
        }
    }
}

void time_sync_on_wifi_ready(void)
{
    s_wifi_ready = true;
    s_next_retry_ms = 0;
    (void)time_sync_start();
}

void time_sync_poll(uint32_t now_ms)
{
    const time_port_t *tp = time_port_get();
    bool done = false;
    bool ok = false;
    int64_t epoch = 0;

    s_now_ms = now_ms;
    time_sync_save_last(now_ms, false);
    if (!s_wifi_ready || tp == NULL || tp->poll_sync == NULL) {
        return;
    }

    if (s_state == TIME_SYNC_STATE_SYNCING) {
        if (tp->poll_sync(&done, &ok, &epoch) != PORT_OK) {
            return;
        }

        if (!done) {
            return;
        }

        time_sync_on_finish(ok, epoch, now_ms);
        return;
    }

    if (s_state == TIME_SYNC_STATE_SYNCED &&
        s_ever_synced &&
        (now_ms - s_last_success_ms) >= TIME_SYNC_RESYNC_MS) {
        (void)time_sync_start();
        return;
    }

    if (s_state == TIME_SYNC_STATE_UNKNOWN &&
        s_next_retry_ms != 0u &&
        now_ms >= s_next_retry_ms) {
        s_next_retry_ms = 0;
        (void)time_sync_start();
    }
}

time_sync_request_result_t time_sync_request_now(void)
{
    if (!s_wifi_ready) {
        return TIME_SYNC_REQUEST_NO_NETWORK;
    }

    if (s_state == TIME_SYNC_STATE_SYNCING) {
        return TIME_SYNC_REQUEST_BUSY;
    }

    if (!time_sync_start()) {
        return TIME_SYNC_REQUEST_BUSY;
    }

    s_next_retry_ms = 0;
    return TIME_SYNC_REQUEST_OK;
}

bool time_sync_is_valid(void)
{
    /* A periodic or reconnect resync keeps the clock that is already set:
     * dropping validity for the second or two the NTP round trip takes made
     * every day-keyed value (dispensed today, daily limit, eaten today) read
     * as day 0 and published zeros. */
    return s_state == TIME_SYNC_STATE_SYNCED ||
           (s_state == TIME_SYNC_STATE_SYNCING && s_ever_synced);
}

bool time_sync_set_external(int64_t epoch)
{
    uint32_t now_ms = s_now_ms;
    const time_port_t *tp = time_port_get();
    int64_t cur = 0;

    if (epoch < TIME_SYNC_MIN_EPOCH || tp == NULL || tp->set_utc_epoch == NULL) {
        return false;
    }
    if (s_source == TIME_SYNC_SOURCE_NTP && s_state == TIME_SYNC_STATE_SYNCED &&
        (now_ms - s_last_success_ms) < TIME_SYNC_RESYNC_MS &&
        time_sync_get_utc_epoch(&cur)) {
        int64_t d = cur - epoch;

        if (d < TIME_SYNC_EXT_TOLERANCE_S && d > -TIME_SYNC_EXT_TOLERANCE_S) {
            return true;        /* NTP is fresh and agrees: keep it */
        }
    }
    if (tp->set_utc_epoch(epoch) != PORT_OK) {
        return false;
    }
    {
        bool was_valid = time_sync_is_valid();

        if (s_state != TIME_SYNC_STATE_SYNCING) {
            s_state = TIME_SYNC_STATE_SYNCED;
        }
        s_ever_synced = true;
        s_source = TIME_SYNC_SOURCE_EXTERNAL;
        time_sync_save_last(s_now_ms, true);
        if (!was_valid) {
            app_log_info("time", "clock set by Home Assistant utc=%lu", (unsigned long)epoch);
            mqtt_config_publish_snapshot();
        }
    }
    return true;
}

time_sync_source_t time_sync_source(void)
{
    return time_sync_is_valid() ? s_source : TIME_SYNC_SOURCE_NONE;
}

const char *time_sync_source_wire(void)
{
    switch (time_sync_source()) {
    case TIME_SYNC_SOURCE_NTP:
        return "ntp";
    case TIME_SYNC_SOURCE_RTC:
        return "rtc";
    case TIME_SYNC_SOURCE_EXTERNAL:
        return "ha";
    default:
        return "none";
    }
}

bool time_sync_get_utc_epoch(int64_t *epoch_out)
{
    const time_port_t *tp = time_port_get();

    if (epoch_out == NULL || tp == NULL || tp->get_utc_epoch == NULL) {
        return false;
    }

    return tp->get_utc_epoch(epoch_out) == PORT_OK;
}

void time_sync_test_reset(void)
{
    s_source = TIME_SYNC_SOURCE_NONE;
    s_now_ms = 0u;
    s_saved_ms = 0u;
    s_saved_once = false;
    s_ever_synced = false;
    s_state = TIME_SYNC_STATE_UNKNOWN;
    s_wifi_ready = false;
    s_last_success_ms = 0;
    s_next_retry_ms = 0;
}
