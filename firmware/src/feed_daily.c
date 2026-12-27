/*
 * Daily norm accounting — spec/30-processes/feed-daily.md
 */

#include "feed_daily.h"

static bool s_day_valid;
static uint16_t s_day_key;
static bool s_leftover_pending;
static uint16_t s_leftover_g;
static uint16_t s_dispensed_g;
static uint16_t s_eaten_g;
static bool s_dirty;

static bool s_stable_valid;
static uint16_t s_stable_ref_g;
static uint8_t s_stable_count;

static uint16_t sat_add_u16(uint16_t a, uint32_t b)
{
    uint32_t sum = (uint32_t)a + b;

    return (sum > 0xFFFFu) ? 0xFFFFu : (uint16_t)sum;
}

void feed_daily_reset(void)
{
    s_day_valid = false;
    s_day_key = 0u;
    s_leftover_pending = false;
    s_leftover_g = 0u;
    s_dispensed_g = 0u;
    s_eaten_g = 0u;
    s_dirty = false;
    s_stable_valid = false;
    s_stable_ref_g = 0u;
    s_stable_count = 0u;
}

static bool feed_daily_stable(uint16_t bowl_g)
{
    uint16_t diff;

    if (!s_stable_valid) {
        s_stable_valid = true;
        s_stable_ref_g = bowl_g;
        s_stable_count = 1u;
        return false;
    }

    diff = (bowl_g > s_stable_ref_g) ? (uint16_t)(bowl_g - s_stable_ref_g)
                                     : (uint16_t)(s_stable_ref_g - bowl_g);
    if (diff > FEED_DAILY_STABLE_BAND_G) {
        s_stable_ref_g = bowl_g;
        s_stable_count = 1u;
        return false;
    }

    if (s_stable_count < FEED_DAILY_STABLE_SAMPLES) {
        s_stable_count++;
    }

    return s_stable_count >= FEED_DAILY_STABLE_SAMPLES;
}

bool feed_daily_poll(uint16_t day_key, bool bowl_known, uint16_t bowl_g)
{
    bool changed = s_dirty;
    bool stable = false;

    if (!bowl_known) {
        s_stable_valid = false;
        s_stable_count = 0u;
    } else {
        stable = feed_daily_stable(bowl_g);
    }

    if (!s_day_valid || day_key != s_day_key) {
        s_day_valid = true;
        s_day_key = day_key;
        s_dispensed_g = 0u;
        s_eaten_g = 0u;
        s_leftover_g = 0u;
        s_leftover_pending = true;
        changed = true;
    }

    s_dirty = false;

    if (!stable) {
        return changed;
    }

    if (s_leftover_pending) {
        /* Food dispensed before the first stable reading is not leftover. */
        s_leftover_g = (bowl_g > s_dispensed_g) ? (uint16_t)(bowl_g - s_dispensed_g) : 0u;
        s_leftover_pending = false;
        changed = true;
    }

    {
        uint32_t offered = (uint32_t)s_leftover_g + (uint32_t)s_dispensed_g;

        if (offered > bowl_g) {
            uint32_t eaten = offered - bowl_g;

            if (eaten > 0xFFFFu) {
                eaten = 0xFFFFu;
            }
            if ((uint16_t)eaten > s_eaten_g) {
                s_eaten_g = (uint16_t)eaten;
                changed = true;
            }
        }
    }

    return changed;
}

void feed_daily_on_dispensed(int32_t grams)
{
    if (grams <= 0) {
        return;
    }

    s_dispensed_g = sat_add_u16(s_dispensed_g, (uint32_t)grams);
    s_dirty = true;
    /* Bowl jumps up after a dispense: restart the stability window. */
    s_stable_valid = false;
    s_stable_count = 0u;
}

uint8_t feed_daily_slot_grams(uint8_t planned_g, uint16_t cum_planned_g)
{
    uint32_t offered = (uint32_t)s_leftover_g + (uint32_t)s_dispensed_g;
    uint32_t need;

    if (planned_g == 0u) {
        return 0u;
    }

    if ((uint32_t)cum_planned_g <= offered) {
        return 0u;
    }

    need = (uint32_t)cum_planned_g - offered;
    if (need > planned_g) {
        need = planned_g;
    }

    if (need < FEED_DAILY_MIN_DISPENSE_G) {
        return 0u;
    }

    return (uint8_t)need;
}

bool feed_daily_day_valid(void)
{
    return s_day_valid;
}

uint16_t feed_daily_leftover_g(void)
{
    return s_leftover_g;
}

uint16_t feed_daily_dispensed_g(void)
{
    return s_dispensed_g;
}

uint16_t feed_daily_eaten_g(void)
{
    return s_eaten_g;
}
