/*
 * Display / child lock / portion / dispense progress over MQTT
 */

#ifndef MQTT_DEVICE_H
#define MQTT_DEVICE_H

#include <stdbool.h>
#include <stddef.h>

#include "dispense.h"
#include "port_err.h"

typedef void (*mqtt_device_apply_fn)(void);

void mqtt_device_set_device_id(const char *device_id);
void mqtt_device_set_apply_fn(mqtt_device_apply_fn fn);
void mqtt_device_publish_settings(void);
void mqtt_device_publish_progress(const dispense_progress_t *p);
void mqtt_device_connect_snapshot(void);
void mqtt_device_on_outbox_reset(void);
bool mqtt_device_format_display(char *buf, size_t len);
bool mqtt_device_format_progress(const dispense_progress_t *p, char *buf, size_t len);
port_err_t mqtt_device_handle_display(const void *payload, size_t len);
port_err_t mqtt_device_handle_child_lock(const void *payload, size_t len);
port_err_t mqtt_device_handle_portion(const void *payload, size_t len);
void mqtt_device_test_reset(void);

#endif /* MQTT_DEVICE_H */
