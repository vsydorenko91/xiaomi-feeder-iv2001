/*
 * Eaten-today tracking — spec/30-processes/eaten-today.md
 */

#include "eaten_today.h"

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>

#include "config_keys.h"
#include "config_port.h"
#include "time_local.h"
#include "feed_history.h"

static weight_dg_t s_total_dg;
static uint32_t s_day;
static uint32_t s_meals, s_first_ms, s_last_ms;
static weight_dg_t s_seen_dg, s_session_dg;

static void meals_reset(void)
{
    s_meals = 0u;
    s_seen_dg = 0;
    s_session_dg = 0;
}
static weight_dg_t s_ref_dg;
static bool s_ref_valid;
static unsigned s_rise_samples;
/* Last counted drop, for the tilt/lift undo. */
static weight_dg_t s_undo_ref_dg;
static weight_dg_t s_undo_dg;
static unsigned s_undo_left;
/* Sanity cap: today's eaten total can not exceed what was available — the
 * bowl level when tracking started, plus feeder dispenses, plus food added
 * by hand (confirmed rises). RAM only; re-anchored after a boot. */
static bool s_cap_valid;
static int32_t s_cap_base_dg;
static uint32_t s_cap_disp_base_g;
static int32_t s_cap_added_dg;
static uint32_t s_cap_day;
static weight_dg_t s_win[EATEN_TODAY_SETTLE_SAMPLES];
static unsigned s_win_len;
static unsigned s_win_head;

static void eaten_today_cap_reset(void);

static void eaten_today_persist(void)
{
    const config_port_t *cfg = config_port_get();
    char buf[16];

    if (cfg == NULL) {
        return;
    }
    (void)snprintf(buf, sizeof(buf), "%lu", (unsigned long)s_day);
    (void)cfg->write(CONFIG_GROUP_EATEN, CONFIG_KEY_EATEN_DAY, buf);
    (void)snprintf(buf, sizeof(buf), "%lu", (unsigned long)s_total_dg);
    (void)cfg->write(CONFIG_GROUP_EATEN, CONFIG_KEY_EATEN_DG, buf);
    (void)snprintf(buf, sizeof(buf), "%u", (unsigned)EATEN_TODAY_SCHEMA_VERSION);
    (void)cfg->write(CONFIG_GROUP_EATEN, CONFIG_KEY_EATEN_VER, buf);
    (void)snprintf(buf, sizeof(buf), "%lu", (unsigned long)s_meals);
    (void)cfg->write(CONFIG_GROUP_EATEN, "meals", buf);
}

static bool eaten_today_read_u32(const char *key, uint32_t *out)
{
    const config_port_t *cfg = config_port_get();
    char buf[16];
    char *end = NULL;
    unsigned long v;

    if (cfg == NULL || cfg->read(CONFIG_GROUP_EATEN, key, buf, sizeof(buf)) != PORT_OK) {
        return false;
    }
    v = strtoul(buf, &end, 10);
    if (end == buf || *end != '\0') {
        return false;
    }
    *out = (uint32_t)v;
    return true;
}

void eaten_today_init(uint32_t day_key)
{
    uint32_t day = 0u;
    uint32_t dg = 0u;

    uint32_t ver = 0u;

    eaten_today_test_reset();
    if (eaten_today_read_u32(CONFIG_KEY_EATEN_DAY, &day) &&
        (!eaten_today_read_u32(CONFIG_KEY_EATEN_VER, &ver) ||
         ver != EATEN_TODAY_SCHEMA_VERSION)) {
        /* Totals written by an older firmware may include calibration artefacts. */
        s_day = day_key;
        s_total_dg = 0;
        meals_reset();
        eaten_today_persist();
        return;
    }
    day = 0u;
    if (!eaten_today_read_u32(CONFIG_KEY_EATEN_DAY, &day) ||
        !eaten_today_read_u32(CONFIG_KEY_EATEN_DG, &dg)) {
        s_day = day_key;
        return;
    }
    if (day_key != 0u && day != 0u && day != day_key) {
        s_day = day_key;
        s_total_dg = 0;
        meals_reset();
        eaten_today_persist();
        return;
    }
    s_day = (day != 0u) ? day : day_key;
    s_total_dg = (weight_dg_t)dg;
    s_seen_dg = s_total_dg;
    (void)eaten_today_read_u32("meals", &s_meals);
}

static void eaten_today_cap_reset(void)
{
    s_cap_valid = false;
    s_cap_added_dg = 0;
}

static void eaten_today_cap_anchor(weight_dg_t level)
{
    s_cap_valid = true;
    s_cap_base_dg = (int32_t)level + (int32_t)s_total_dg;
    s_cap_day = s_day;
    s_cap_disp_base_g = feed_history_grams_on_day(s_day);
    s_cap_added_dg = 0;
}

/* How much more may still count as eaten today. */
static int32_t eaten_today_cap_room(void)
{
    uint32_t disp_g;
    int32_t avail;

    if (!s_cap_valid || s_cap_day != s_day) {
        return INT32_MAX;
    }
    disp_g = feed_history_grams_on_day(s_day);
    avail = s_cap_base_dg + s_cap_added_dg + EATEN_TODAY_CAP_SLACK_DG +
            (int32_t)WEIGHT_G_TO_DG(disp_g > s_cap_disp_base_g ? disp_g - s_cap_disp_base_g : 0u);
    return avail - (int32_t)s_total_dg;
}

static void eaten_today_rollover(uint32_t day_key)
{
    if (day_key == 0u) {
        return;
    }
    if (s_day == 0u) {
        s_day = day_key;
        eaten_today_persist();
    } else if (s_day != day_key) {
        s_day = day_key;
        s_total_dg = 0;
        meals_reset();
        eaten_today_cap_reset();
        if (s_ref_valid) {
            eaten_today_cap_anchor(s_ref_dg);
        }
        eaten_today_persist();
    }
}

void eaten_today_reset(void)
{
    s_total_dg = 0;
    meals_reset();
    eaten_today_cap_reset();
    eaten_today_invalidate();
    eaten_today_persist();
}

void eaten_today_invalidate(void)
{
    s_ref_valid = false;
    s_undo_left = 0u;
    s_rise_samples = 0u;
    s_win_len = 0u;
    s_win_head = 0u;
}

/* Push a sample; true with the window mean when the last N samples agree
 * within the settle band. */
static bool eaten_today_settled(weight_dg_t dg, weight_dg_t *mean_out)
{
    weight_dg_t lo;
    weight_dg_t hi;
    int32_t sum = 0;
    unsigned i;

    s_win[s_win_head] = dg;
    s_win_head = (s_win_head + 1u) % EATEN_TODAY_SETTLE_SAMPLES;
    if (s_win_len < EATEN_TODAY_SETTLE_SAMPLES) {
        s_win_len++;
    }
    if (s_win_len < EATEN_TODAY_SETTLE_SAMPLES) {
        return false;
    }

    lo = s_win[0];
    hi = s_win[0];
    for (i = 0u; i < EATEN_TODAY_SETTLE_SAMPLES; i++) {
        if (s_win[i] < lo) {
            lo = s_win[i];
        }
        if (s_win[i] > hi) {
            hi = s_win[i];
        }
        sum += s_win[i];
    }
    if ((hi - lo) > EATEN_TODAY_SETTLE_BAND_DG) {
        return false;
    }

    *mean_out = (weight_dg_t)((sum + (int32_t)(EATEN_TODAY_SETTLE_SAMPLES / 2u)) /
                              (int32_t)EATEN_TODAY_SETTLE_SAMPLES);
    return true;
}

void eaten_today_on_idle_sample(weight_dg_t presented_dg, bool usable, uint32_t day_key)
{
    weight_dg_t level;

    eaten_today_rollover(day_key);

    if (!usable) {
        eaten_today_invalidate();
        return;
    }
    if (!eaten_today_settled(presented_dg, &level)) {
        return;
    }
    if (!s_ref_valid) {
        s_ref_dg = level;
        s_ref_valid = true;
        if (!s_cap_valid || s_cap_day != s_day) {
            eaten_today_cap_anchor(level);
        }
        return;
    }

    if (s_undo_left > 0u) {
        s_undo_left--;
        if (level >= s_undo_ref_dg - EATEN_TODAY_SETTLE_BAND_DG) {
            /* Back to where it was before the "meal": tilt or lift, not eating. */
            s_total_dg = s_total_dg > s_undo_dg ? s_total_dg - s_undo_dg : 0;
            if (s_seen_dg > s_total_dg) {
                s_seen_dg = s_total_dg;
            }
            s_ref_dg = level;
            s_undo_left = 0u;
            s_rise_samples = 0u;
            eaten_today_persist();
            return;
        }
    }
    if (level > s_ref_dg + EATEN_TODAY_SETTLE_BAND_DG) {
        /* Never counted. Rebase only once the rise holds: a paw or a head
         * resting on the bowl lifts the reading for a few seconds, and
         * rebasing on it would count the return to the old level as eaten.
         * Feeder dispenses rebase at once through eaten_today_invalidate(). */
        if (++s_rise_samples >= EATEN_TODAY_RISE_CONFIRM_SAMPLES) {
            s_cap_added_dg += (int32_t)(level - s_ref_dg);   /* topped up by hand */
            s_ref_dg = level;
            s_rise_samples = 0u;
        }
        return;
    }
    s_rise_samples = 0u;
    if (s_ref_dg - level >= EATEN_TODAY_MIN_EATEN_DG) {
        int32_t delta = (int32_t)(s_ref_dg - level);
        int32_t room = eaten_today_cap_room();

        if (delta > room) {
            delta = room > 0 ? room : 0;
        }
        if (delta > 0) {
            if (s_undo_left == 0u) {
                s_undo_ref_dg = s_ref_dg;      /* level before this drop */
                s_undo_dg = 0;
            }
            s_undo_dg += (weight_dg_t)delta;
            s_undo_left = EATEN_TODAY_UNDO_SAMPLES;
        }
        s_total_dg += (weight_dg_t)delta;
        s_ref_dg = level;
        if (delta > 0) {
            eaten_today_persist();
        }
    }
}

uint32_t eaten_today_meals(void)
{
    return s_meals;
}

bool eaten_today_meal_tick(uint32_t now_ms, weight_dg_t *amount, uint32_t *duration_s)
{
    bool closed = false;
    if (s_session_dg > 0 && (uint32_t)(now_ms - s_last_ms) >= 120000u) {
        *amount = s_session_dg;
        *duration_s = (s_last_ms - s_first_ms) / 1000u;
        s_session_dg = 0;
        closed = true;
    }
    if (s_total_dg > s_seen_dg) {
        if (s_session_dg == 0) {
            s_first_ms = now_ms;
            s_meals++;
            eaten_today_persist();
        }
        s_session_dg += s_total_dg - s_seen_dg;
        s_last_ms = now_ms;
        s_seen_dg = s_total_dg;
    }
    return closed;
}

weight_dg_t eaten_today_total_dg(void)
{
    return s_total_dg;
}

uint32_t eaten_today_day_key_now(void)
{
    time_local_t t;

    if (!time_local_now(&t)) {
        return 0u;
    }
    return (uint32_t)t.year * 10000u + (uint32_t)t.month * 100u + (uint32_t)t.day;
}

void eaten_today_test_reset(void)
{
    s_total_dg = 0;
    meals_reset();
    s_day = 0u;
    s_ref_dg = 0;
    s_ref_valid = false;
    s_rise_samples = 0u;
    s_undo_left = 0u;
    eaten_today_cap_reset();
    s_cap_day = 0u;
    s_win_len = 0u;
    s_win_head = 0u;
}
