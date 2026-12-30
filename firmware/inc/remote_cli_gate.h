/*
 * Remote console gate (HA switch "Remote console")
 */

#ifndef REMOTE_CLI_GATE_H
#define REMOTE_CLI_GATE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "port_err.h"

#define REMOTE_CLI_GATE_MS  (60u * 60u * 1000u)   /* [tune] auto-close after 1 h */

bool remote_cli_gate_open(void);
void remote_cli_gate_set(bool open);
port_err_t remote_cli_gate_handle(const void *payload, size_t len);
void remote_cli_gate_poll(uint32_t now_ms);
void remote_cli_gate_set_device_id(const char *device_id);
void remote_cli_gate_publish(bool force);
void remote_cli_gate_connect_snapshot(void);
void remote_cli_gate_test_reset(void);

#endif /* REMOTE_CLI_GATE_H */
