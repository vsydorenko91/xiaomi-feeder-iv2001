/*
 * Slot health confirm after bank swap — spec/30-processes/ota-flow.md
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "FreeRTOS.h"
#include "task.h"

#include "app_log.h"
#include "boot_bank_target.h"
#include "config_keys.h"
#include "config_port.h"
#include "ota_slot_health.h"
#include "wifi_cred.h"

#define OTA_SLOT_CONFIRM_MS 60000u
/* A fresh image must reach the broker within this window or it is struck. */
#define OTA_SLOT_MQTT_DEADLINE_MS (5u * 60u * 1000u)

static bool s_unverified;
static bool s_timer_running;
static TickType_t s_deadline;
static bool s_need_mqtt;
static bool s_mqtt_seen;
static TickType_t s_mqtt_deadline;

/* Weak so host builds and the bootloader need no reboot hook. */
__attribute__((weak)) void ota_slot_health_reboot(void)
{
}

__attribute__((weak)) bool ota_slot_health_can_reboot(void)
{
    return true;
}

void ota_slot_health_on_mqtt_connected(void)
{
    if (s_need_mqtt && !s_mqtt_seen) {
        s_mqtt_seen = true;
        app_log_info("ota", "unverified slot reached MQTT");
    }
}

static void ota_slot_health_increment_boot_count(const config_port_t *cfg)
{
    char buf[16];
    unsigned long count = 0;
    char *end;

    if (cfg->read(CONFIG_GROUP_SYSTEM, CONFIG_KEY_BOOT_COUNT, buf, sizeof(buf)) == PORT_OK) {
        count = strtoul(buf, &end, 10);
        if (end == buf) {
            count = 0;
        }
    }

    snprintf(buf, sizeof(buf), "%lu", count + 1u);
    cfg->write(CONFIG_GROUP_SYSTEM, CONFIG_KEY_BOOT_COUNT, buf);
}

static void ota_slot_health_clear_boot_count(const config_port_t *cfg)
{
    cfg->write(CONFIG_GROUP_SYSTEM, CONFIG_KEY_BOOT_COUNT, "0");
}

void ota_slot_health_on_boot(void)
{
    const config_port_t *cfg = config_port_get();

    s_unverified = boot_bank_query_unverified();
    s_timer_running = false;
    s_deadline = 0;

    if (!s_unverified) {
        return;
    }

    ota_slot_health_increment_boot_count(cfg);
    s_timer_running = true;
    s_deadline = xTaskGetTickCount() + pdMS_TO_TICKS(OTA_SLOT_CONFIRM_MS);
    /*
     * A freshly swapped image must also prove it can reach the broker, so an
     * update that breaks Wi-Fi/MQTT is rolled back by the strike counter.
     * The fallback image (rolled back) only needs to stay up, so a dead
     * broker can never cause a reboot loop.
     */
    s_mqtt_seen = false;
    s_need_mqtt = !boot_bank_peek_rollback_mark() && wifi_cred_is_stored(cfg);
    s_mqtt_deadline = xTaskGetTickCount() + pdMS_TO_TICKS(OTA_SLOT_MQTT_DEADLINE_MS);
    app_log_info("ota", "unverified slot — confirm timer started%s",
                 s_need_mqtt ? " (needs MQTT)" : "");
}

uint32_t ota_slot_health_poll_ms(void)
{
    if (!s_timer_running) {
        return 0;
    }

    if (s_need_mqtt && !s_mqtt_seen) {
        if (xTaskGetTickCount() >= s_mqtt_deadline && ota_slot_health_can_reboot()) {
            app_log_error("ota", "unverified slot never reached MQTT — rebooting (strike)");
            s_timer_running = false;
            ota_slot_health_reboot();
        }
        return 1000;
    }

    if (xTaskGetTickCount() >= s_deadline) {
        const config_port_t *cfg = config_port_get();

        s_timer_running = false;
        if (boot_bank_confirm_boot() != 0) {
            app_log_error("ota", "slot confirm failed");
            return 0;
        }

        ota_slot_health_clear_boot_count(cfg);
        s_unverified = false;
        app_log_info("ota", "slot health confirmed");
        return 0;
    }

    return 1000;
}
