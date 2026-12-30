/*
 * cmd/time — clock from Home Assistant
 */

#ifndef MQTT_TIME_H
#define MQTT_TIME_H

#include <stddef.h>

#include "port_err.h"

port_err_t mqtt_time_handle(const void *payload, size_t len);

#endif /* MQTT_TIME_H */
