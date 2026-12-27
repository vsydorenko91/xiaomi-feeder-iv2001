/*
 * Power policy MQTT publisher — spec/30-processes/power-state-machine.md § Battery policy
 */

#ifndef MQTT_POWER_H
#define MQTT_POWER_H

#include <stdbool.h>
#include <stddef.h>

#include "port_err.h"
#include "power_policy.h"

bool mqtt_power_format_snapshot(char *buf, size_t len);
void mqtt_power_set_device_id(const char *device_id);
void mqtt_power_publish_snapshot(void);
void mqtt_power_connect_snapshot(void);
void mqtt_power_on_outbox_reset(void);
void mqtt_power_sync(power_level_t level, bool display_on);
port_err_t mqtt_power_handle(const void *payload, size_t len);
void mqtt_power_test_reset(void);

#endif /* MQTT_POWER_H */
