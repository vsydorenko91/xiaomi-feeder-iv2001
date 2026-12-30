/*
 * Remote console gate — spec/30-processes/uart-console.md § Security
 *
 * The telnet console on port 2323 accepts sessions only while the Home
 * Assistant switch "Remote console" is on (cmd/console ON|OFF). The gate
 * closes itself after REMOTE_CLI_GATE_MS and is closed after every boot.
 */

#include "remote_cli_gate.h"

#include <string.h>

#include "app_log.h"
#include "mqtt_outbox.h"
#include "mqtt_topics.h"

static char s_topic[96];
static volatile bool s_open;
static bool s_arm_pending;       /* opened by a command, deadline set on the next tick */
static uint32_t s_deadline_ms;
static bool s_published;
static bool s_pub_open;

bool remote_cli_gate_open(void)
{
    return s_open;
}

void remote_cli_gate_set(bool open)
{
    if (open == s_open && !open) {
        return;
    }
    s_open = open;
    s_arm_pending = open;
    app_log_info("cli", "remote console %s", open ? "enabled" : "disabled");
}

port_err_t remote_cli_gate_handle(const void *payload, size_t len)
{
    if (payload == NULL) {
        return PORT_ERR_INVALID_ARG;
    }
    if ((len == 2u && memcmp(payload, "ON", 2) == 0) ||
        (len == 4u && memcmp(payload, "true", 4) == 0)) {
        remote_cli_gate_set(true);
    } else if ((len == 3u && memcmp(payload, "OFF", 3) == 0) ||
               (len == 5u && memcmp(payload, "false", 5) == 0)) {
        remote_cli_gate_set(false);
    } else {
        return PORT_ERR_INVALID_ARG;
    }
    remote_cli_gate_publish(true);
    return PORT_OK;
}

void remote_cli_gate_poll(uint32_t now_ms)
{
    if (s_open && s_arm_pending) {
        s_arm_pending = false;
        s_deadline_ms = now_ms + REMOTE_CLI_GATE_MS;
    } else if (s_open && (int32_t)(now_ms - s_deadline_ms) >= 0) {
        remote_cli_gate_set(false);
    }
    remote_cli_gate_publish(false);
}

void remote_cli_gate_set_device_id(const char *device_id)
{
    if (device_id == NULL || device_id[0] == '\0' ||
        mqtt_topic_format(s_topic, sizeof(s_topic), device_id, "console") != PORT_OK) {
        s_topic[0] = '\0';
    }
}

void remote_cli_gate_publish(bool force)
{
    const char *p = s_open ? "ON" : "OFF";

    if (s_topic[0] == '\0') {
        return;
    }
    if (!force && s_published && s_pub_open == s_open) {
        return;
    }
    if (mqtt_outbox_enqueue(s_topic, p, strlen(p), 1, true)) {
        s_published = true;
        s_pub_open = s_open;
    }
}

void remote_cli_gate_connect_snapshot(void)
{
    remote_cli_gate_publish(true);
}

void remote_cli_gate_test_reset(void)
{
    s_open = false;
    s_arm_pending = false;
    s_deadline_ms = 0u;
    s_published = false;
    s_topic[0] = '\0';
}
