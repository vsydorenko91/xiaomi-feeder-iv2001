/*
 * Meal events — spec/30-processes/feed-meals.md
 */

#ifndef MQTT_MEAL_H
#define MQTT_MEAL_H

#include <stdbool.h>
#include <stddef.h>

#include "feed_meals.h"

void mqtt_meal_set_device_id(const char *device_id);
bool mqtt_meal_format(const feed_meal_t *m, char *buf, size_t len);
bool mqtt_meal_publish(const feed_meal_t *m);
void mqtt_meal_test_reset(void);

#endif /* MQTT_MEAL_H */
