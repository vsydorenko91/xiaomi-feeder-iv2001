/*
 * Daily norm accounting — spec/30-processes/feed-daily.md
 *
 * Pure bookkeeping (no ports): leftover carried over at local midnight,
 * grams dispensed today, grams eaten today, and the leftover-aware gram
 * amount for a scheduled slot.
 */

#ifndef FEED_DAILY_H
#define FEED_DAILY_H

#include <stdbool.h>
#include <stdint.h>

/* Below this a scheduled top-up is not worth running the motor. */
#define FEED_DAILY_MIN_DISPENSE_G 5u
/* Consecutive samples within FEED_DAILY_STABLE_DG_G that count as stable. */
#define FEED_DAILY_STABLE_SAMPLES 3u
#define FEED_DAILY_STABLE_BAND_G  2u

void feed_daily_reset(void);

/*
 * Feed the current local day key (any value that changes once per local day)
 * and the current bowl reading. Rolls the counters over when the key changes.
 * Returns true when published values changed.
 */
bool feed_daily_poll(uint16_t day_key, bool bowl_known, uint16_t bowl_g);

/* Grams delivered by a finished dispense job (any source). */
void feed_daily_on_dispensed(int32_t grams);

/*
 * Leftover-aware amount for a scheduled slot.
 *   planned_g     slot's own grams
 *   cum_planned_g sum of today's planned grams up to and including this slot
 * Returns 0 when the slot should be skipped.
 */
uint8_t feed_daily_slot_grams(uint8_t planned_g, uint16_t cum_planned_g);

bool feed_daily_day_valid(void);
uint16_t feed_daily_leftover_g(void);
uint16_t feed_daily_dispensed_g(void);
uint16_t feed_daily_eaten_g(void);

#endif /* FEED_DAILY_H */
