/*
 * Bowl mass helpers for feed policy — spec/30-processes/scheduler-engine.md § Overfill
 */

#ifndef FEED_BOWL_H
#define FEED_BOWL_H

#include <stdbool.h>
#include <stdint.h>

#include "schedule.h"

bool feed_bowl_known_g(uint32_t now_ms, uint16_t *grams_out);
bool feed_overfill_should_skip_schedule(uint32_t now_ms);
/* Daily limit / overfill check without side effects (feed next meal). */
schedule_fire_result_t feed_schedule_precheck(uint32_t now_ms);
schedule_fire_result_t feed_schedule_fire(uint8_t g, uint32_t now_ms);

/* A scheduled feed with the bowl off is held and given when the bowl is back
 * within this window, else dropped. */
#define FEED_BOWL_RETRY_MS  (3u * 60u * 60u * 1000u)   /* [tune] */
bool feed_bowl_missing(uint32_t now_ms);
bool feed_bowl_pending(void);
void feed_bowl_pending_poll(uint32_t now_ms);
void feed_bowl_test_reset(void);

#endif /* FEED_BOWL_H */
