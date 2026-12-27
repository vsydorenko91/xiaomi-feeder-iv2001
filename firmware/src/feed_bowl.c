/*
 * Bowl mass helpers for feed policy — spec/30-processes/scheduler-engine.md § Overfill
 */

#include "feed_bowl.h"

#include "app.h"
#include "bowl_mass_present.h"
#include "dispense.h"
#include "feed_config.h"
#include "feed_daily.h"
#include "feed_meals.h"
#include "time_local.h"
#include "time_sync.h"
#include "weight_port.h"
#include "weight_units.h"

bool feed_bowl_known_g(uint32_t now_ms, uint16_t *grams_out)
{
    const weight_port_t *wp = weight_port_get();
    app_bowl_dg_snapshot_t snap;
    weight_cal_status_t cal = WEIGHT_CAL_UNCALIBRATED;
    weight_dg_t present_dg = 0;
    bowl_mass_status_t status;

    if (grams_out != NULL) {
        *grams_out = 0u;
    }

    if (wp != NULL && wp->get_cal_status != NULL) {
        cal = wp->get_cal_status();
    }

    if (!app_bowl_dg_snapshot(now_ms, &snap)) {
        return false;
    }

    status = bowl_mass_present_dg(cal, snap.valid, snap.dg, &present_dg);
    if (status != BOWL_MASS_KNOWN) {
        return false;
    }

    if (grams_out != NULL) {
        *grams_out = weight_dg_to_display_g(present_dg);
    }

    return true;
}

bool feed_overfill_should_skip_schedule(uint32_t now_ms)
{
    uint16_t bowl_g = 0u;

    if (!feed_config_overfill_enabled_get()) {
        return false;
    }

    if (!feed_bowl_known_g(now_ms, &bowl_g)) {
        return false;
    }

    return bowl_g >= feed_config_overfill_threshold_g_get();
}

schedule_fire_result_t feed_schedule_fire(uint8_t g, uint32_t now_ms)
{
    dispense_submit_result_t result;

    if (feed_overfill_should_skip_schedule(now_ms)) {
        return SCHEDULE_FIRE_SKIPPED_FULL;
    }

    result = dispense_submit_grams(g, DISPENSE_SOURCE_SCHEDULE);
    switch (result) {
    case DISPENSE_SUBMIT_OK:
        return SCHEDULE_FIRE_OK;
    case DISPENSE_SUBMIT_BUSY:
        return SCHEDULE_FIRE_BUSY;
    default:
        return SCHEDULE_FIRE_REJECTED;
    }
}

static bool feed_local_now(time_local_t *now)
{
    if (now == NULL || !time_sync_is_valid()) {
        return false;
    }

    return time_local_now(now);
}

static uint16_t feed_day_key(const time_local_t *now)
{
    return (uint16_t)(((uint16_t)(now->year & 0x3Fu) << 9) |
                      ((uint16_t)(now->month & 0x0Fu) << 5) |
                      (uint16_t)(now->day & 0x1Fu));
}

bool feed_daily_tick(uint32_t now_ms)
{
    time_local_t now;
    uint16_t bowl_g = 0u;
    bool known;

    if (!feed_local_now(&now)) {
        return false;
    }

    known = feed_bowl_known_g(now_ms, &bowl_g);
    if (dispense_is_active()) {
        known = false;
    }

    feed_meals_poll(feed_day_key(&now), now_ms, known, bowl_g);
    return feed_daily_poll(feed_day_key(&now), known, bowl_g);
}

uint16_t feed_daily_norm_today_g(void)
{
    time_local_t now;
    uint16_t total = 0u;

    if (!feed_local_now(&now)) {
        return 0u;
    }

    schedule_planned_grams(now.wday_mon0, 24u * 60u, NULL, &total);
    return total;
}

schedule_fire_result_t feed_schedule_fire_slot(uint8_t hour,
                                               uint8_t min,
                                               uint8_t g,
                                               uint32_t now_ms)
{
    time_local_t now;
    uint16_t through = 0u;
    uint8_t grams;

    if (!feed_config_daily_norm_enabled_get() || !feed_local_now(&now)) {
        return feed_schedule_fire(g, now_ms);
    }

    (void)feed_daily_tick(now_ms);
    schedule_planned_grams(now.wday_mon0,
                           (uint16_t)((uint16_t)hour * 60u + (uint16_t)min),
                           &through,
                           NULL);
    grams = feed_daily_slot_grams(g, through);
    if (grams == 0u) {
        return SCHEDULE_FIRE_SKIPPED_FULL;
    }

    return feed_schedule_fire(grams, now_ms);
}
