/*
 * Meal detection from bowl weight — spec/30-processes/feed-meals.md
 */

#include "feed_meals.h"

#include <stddef.h>

#define FEED_MEALS_QUEUE 4u

typedef enum {
    MEALS_IDLE = 0,
    MEALS_EATING,
} meals_state_t;

static meals_state_t s_state;
static bool s_have_base;
static uint16_t s_base_g;
static uint16_t s_run_ref_g;
static uint8_t s_run;
static bool s_have_prev;
static uint16_t s_prev_g;

static uint16_t s_start_g;
static uint32_t s_start_ms;
static uint32_t s_last_change_ms;

static uint32_t s_day_key;
static bool s_day_valid;
static uint8_t s_today_count;
static uint16_t s_today_g;
static bool s_have_last;
static uint32_t s_last_ended_ms;

static feed_meal_t s_queue[FEED_MEALS_QUEUE];
static uint8_t s_q_head;
static uint8_t s_q_len;

static uint16_t absdiff(uint16_t a, uint16_t b)
{
    return (a > b) ? (uint16_t)(a - b) : (uint16_t)(b - a);
}

void feed_meals_reset(void)
{
    s_state = MEALS_IDLE;
    s_have_base = false;
    s_base_g = 0u;
    s_run_ref_g = 0u;
    s_run = 0u;
    s_have_prev = false;
    s_prev_g = 0u;
    s_start_g = 0u;
    s_start_ms = 0u;
    s_last_change_ms = 0u;
    s_day_key = 0u;
    s_day_valid = false;
    s_today_count = 0u;
    s_today_g = 0u;
    s_have_last = false;
    s_last_ended_ms = 0u;
    s_q_head = 0u;
    s_q_len = 0u;
}

static void meals_push(const feed_meal_t *m)
{
    uint8_t idx;

    if (s_q_len == FEED_MEALS_QUEUE) {
        s_q_head = (uint8_t)((s_q_head + 1u) % FEED_MEALS_QUEUE);
        s_q_len--;
    }
    idx = (uint8_t)((s_q_head + s_q_len) % FEED_MEALS_QUEUE);
    s_queue[idx] = *m;
    s_q_len++;
}

bool feed_meals_pop(feed_meal_t *out)
{
    if (s_q_len == 0u) {
        return false;
    }
    if (out != NULL) {
        *out = s_queue[s_q_head];
    }
    s_q_head = (uint8_t)((s_q_head + 1u) % FEED_MEALS_QUEUE);
    s_q_len--;
    return true;
}

static void meals_abort(void)
{
    s_state = MEALS_IDLE;
    s_have_base = false;
    s_run = 0u;
    s_have_prev = false;
}

void feed_meals_poll(uint32_t day_key, uint32_t now_ms, bool bowl_known, uint16_t bowl_g)
{
    bool stable;

    if (!s_day_valid || day_key != s_day_key) {
        s_day_key = day_key;
        s_day_valid = true;
        s_today_count = 0u;
        s_today_g = 0u;
        s_have_last = false;
    }

    if (!bowl_known) {
        /* Bowl lifted or dispense running: whatever was in progress is void. */
        meals_abort();
        return;
    }

    if (s_run > 0u && absdiff(bowl_g, s_run_ref_g) <= FEED_MEALS_BAND_G) {
        if (s_run < 255u) {
            s_run++;
        }
    } else {
        s_run_ref_g = bowl_g;
        s_run = 1u;
    }
    stable = s_run >= FEED_MEALS_STABLE_SAMPLES;

    if (s_have_prev && absdiff(bowl_g, s_prev_g) > 1u) {
        s_last_change_ms = now_ms;
    }
    s_prev_g = bowl_g;
    s_have_prev = true;

    if (s_state == MEALS_IDLE) {
        if (!s_have_base) {
            if (stable) {
                s_base_g = bowl_g;
                s_have_base = true;
            }
            return;
        }
        if (s_run >= FEED_MEALS_TOPUP_SAMPLES &&
            s_run_ref_g > s_base_g + FEED_MEALS_BAND_G) {
            s_base_g = bowl_g;        /* food added (manual top-up) */
            return;
        }
        if ((uint32_t)bowl_g + FEED_MEALS_START_DROP_G <= s_base_g) {
            s_state = MEALS_EATING;
            s_start_g = s_base_g;
            s_start_ms = now_ms;
            s_last_change_ms = now_ms;
        } else if (stable && (uint32_t)bowl_g + 1u >= s_base_g) {
            s_base_g = bowl_g;        /* settle within 1 g; bigger drops count */
        }
        return;
    }

    /* MEALS_EATING */
    if (bowl_g > s_start_g + FEED_MEALS_REFILL_G) {
        meals_abort();                /* bowl refilled mid-session */
        return;
    }
    if (stable && (uint32_t)(now_ms - s_last_change_ms) >= FEED_MEALS_END_QUIET_MS) {
        uint16_t end_g = bowl_g;

        if (end_g + FEED_MEALS_MIN_G <= s_start_g) {
            feed_meal_t m;

            m.grams = (uint16_t)(s_start_g - end_g);
            m.duration_s = (uint32_t)(s_last_change_ms - s_start_ms) / 1000u;
            m.ended_ms = s_last_change_ms;
            meals_push(&m);
            if (s_today_count < 255u) {
                s_today_count++;
            }
            s_today_g = (uint16_t)(s_today_g + m.grams);
            s_have_last = true;
            s_last_ended_ms = m.ended_ms;
        }
        s_state = MEALS_IDLE;
        s_base_g = end_g;
        s_have_base = true;
    }
}

bool feed_meals_eating(void)
{
    return s_state == MEALS_EATING;
}

uint8_t feed_meals_today_count(void)
{
    return s_today_count;
}

uint16_t feed_meals_today_g(void)
{
    return s_today_g;
}

bool feed_meals_last_ended_ms(uint32_t *out)
{
    if (!s_have_last) {
        return false;
    }
    if (out != NULL) {
        *out = s_last_ended_ms;
    }
    return true;
}
