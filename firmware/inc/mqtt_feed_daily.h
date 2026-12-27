/*
 * Daily norm MQTT publisher — spec/30-processes/feed-daily.md
 */

#ifndef MQTT_FEED_DAILY_H
#define MQTT_FEED_DAILY_H

#include <stdbool.h>
#include <stddef.h>

#include "port_err.h"

bool mqtt_feed_daily_format_snapshot(char *buf, size_t len);
void mqtt_feed_daily_set_device_id(const char *device_id);
void mqtt_feed_daily_publish_snapshot(void);
void mqtt_feed_daily_connect_snapshot(void);
port_err_t mqtt_feed_daily_handle(const void *payload, size_t len);

void mqtt_feed_daily_test_reset(void);

#endif /* MQTT_FEED_DAILY_H */
