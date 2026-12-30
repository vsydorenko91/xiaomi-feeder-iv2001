/*
 * Bowl mass helpers for feed policy — spec/30-processes/scheduler-engine.md § Overfill
 */

#include "feed_bowl.h"
#include "feed_limit.h"
#include "portion_estimate.h"

#include "app.h"
#include "app_log.h"
#include "bowl_error.h"
#include "problem.h"
#include <string.h>
#include "bowl_mass_present.h"
#include "dispense.h"
#include "feed_config.h"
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

/* Bowl off the scale: a scheduled feed would pour onto the base. */
static uint8_t s_pending_g;
static uint32_t s_pending_since_ms;
static bool s_pending;

bool feed_bowl_missing(uint32_t now_ms)
{
    const weight_port_t *wp = weight_port_get();
    app_bowl_dg_snapshot_t snap;
    weight_cal_status_t cal = WEIGHT_CAL_UNCALIBRATED;

    if (wp != NULL && wp->get_cal_status != NULL) {
        cal = wp->get_cal_status();
    }
    if (!app_bowl_dg_snapshot(now_ms, &snap)) {
        return false;      /* no reading: do not block feeding on doubt */
    }
    return bowl_error_eval(cal, snap.valid, snap.dg) == BOWL_ERROR_BOWL_MISSING;
}

bool feed_bowl_pending(void)
{
    return s_pending;
}

/* Bowl back within FEED_BOWL_RETRY_MS: give the feed that was held back. */
void feed_bowl_pending_poll(uint32_t now_ms)
{
    uint8_t g;

    if (!s_pending) {
        return;
    }
    if ((uint32_t)(now_ms - s_pending_since_ms) >= FEED_BOWL_RETRY_MS) {
        app_log_info("feed", "bowl not back in time: held feed of %u g dropped",
                     (unsigned)s_pending_g);
        s_pending = false;
        return;
    }
    if (dispense_is_active() || feed_bowl_missing(now_ms) ||
        !feed_bowl_known_g(now_ms, NULL)) {
        return;
    }
    g = s_pending_g;
    s_pending = false;
    app_log_info("feed", "bowl back: giving the held feed of %u g", (unsigned)g);
    (void)feed_schedule_fire(g, now_ms);
}

void feed_bowl_test_reset(void)
{
    s_pending = false;
    s_pending_g = 0u;
    s_pending_since_ms = 0u;
}

schedule_fire_result_t feed_schedule_precheck(uint32_t now_ms)
{
    uint32_t rem;

    if (feed_limit_remaining_g(&rem) && WEIGHT_G_TO_DG(rem) < portion_estimate_dg()) {
        return SCHEDULE_FIRE_SKIPPED_LIMIT;
    }
    if (feed_overfill_should_skip_schedule(now_ms)) {
        return SCHEDULE_FIRE_SKIPPED_FULL;
    }
    return SCHEDULE_FIRE_OK;
}

schedule_fire_result_t feed_schedule_fire(uint8_t g, uint32_t now_ms)
{
    dispense_submit_result_t result;

    {
        uint32_t rem;

        if (feed_limit_remaining_g(&rem) && WEIGHT_G_TO_DG(rem) < portion_estimate_dg()) {
            dispense_record_refused(DISPENSE_SOURCE_SCHEDULE, g);
            return SCHEDULE_FIRE_SKIPPED_LIMIT;
        }
    }

    if (feed_overfill_should_skip_schedule(now_ms)) {
        return SCHEDULE_FIRE_SKIPPED_FULL;
    }

    if (feed_bowl_missing(now_ms)) {
        problem_raise(PROBLEM_BOWL_MISSING, NULL);
        s_pending = true;
        s_pending_g = g;
        s_pending_since_ms = now_ms;
        dispense_record_skipped(DISPENSE_SOURCE_SCHEDULE, g, "no_bowl");
        app_log_info("feed", "bowl missing: %u g held until it is back", (unsigned)g);
        return SCHEDULE_FIRE_SKIPPED_NO_BOWL;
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
