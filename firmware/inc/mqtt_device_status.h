/*
 * Device status for Home Assistant — clock source and health counters
 */

#ifndef MQTT_DEVICE_STATUS_H
#define MQTT_DEVICE_STATUS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

void mqtt_device_status_set_device_id(const char *device_id);
int mqtt_device_status_format_health(char *buf, size_t len, uint32_t uptime_s);
void mqtt_device_status_poll(uint32_t now_ms, bool force);
void mqtt_device_status_test_reset(void);

#endif /* MQTT_DEVICE_STATUS_H */
