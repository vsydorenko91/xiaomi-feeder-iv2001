/*
 * Meal detection from bowl weight — spec/30-processes/feed-meals.md
 *
 * Pure logic fed with ~1 Hz bowl samples. A meal is a drop in bowl weight
 * outside of a dispense, ended by 60 s of stable weight.
 */

#ifndef FEED_MEALS_H
#define FEED_MEALS_H

#include <stdbool.h>
#include <stdint.h>

#define FEED_MEALS_STABLE_SAMPLES   3u
#define FEED_MEALS_BAND_G           2u
#define FEED_MEALS_START_DROP_G     3u
#define FEED_MEALS_MIN_G            2u
#define FEED_MEALS_END_QUIET_MS     60000u
/* A paw / nose pressing the bowl must not look like a top-up or refill. */
#define FEED_MEALS_TOPUP_SAMPLES    10u
#define FEED_MEALS_REFILL_G         8u

typedef struct {
    uint16_t grams;
    uint32_t duration_s;
    uint32_t ended_ms;
} feed_meal_t;

void feed_meals_reset(void);
void feed_meals_poll(uint32_t day_key, uint32_t now_ms, bool bowl_known, uint16_t bowl_g);
bool feed_meals_pop(feed_meal_t *out);
bool feed_meals_eating(void);
uint8_t feed_meals_today_count(void);
uint16_t feed_meals_today_g(void);
/* Milliseconds timestamp of the last finished meal; false when none today. */
bool feed_meals_last_ended_ms(uint32_t *out);

#endif /* FEED_MEALS_H */
