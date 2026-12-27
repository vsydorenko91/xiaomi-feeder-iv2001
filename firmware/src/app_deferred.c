/*
 * Commands handed from the httpd task to the app task — spec/30-processes/web-ui.md
 *
 * Single-slot mailbox: the web handler copies the body and returns; the app
 * housekeeping tick (1 s) runs the command in app context.
 */

#include "app_deferred.h"

#include <stdio.h>
#include <string.h>

#include "app_cmd_dispatch.h"
#include "app_log.h"
#include "mqtt_client.h"
#include "mqtt_route.h"
#include "ota_client.h"
#include "ota_slot_health.h"

#define APP_DEFERRED_BODY_MAX  480u
#define APP_DEFERRED_REBOOT_DELAY_MS  1500u

static volatile bool s_pending;
static web_api_route_t s_route;
static char s_body[APP_DEFERRED_BODY_MAX];
static size_t s_len;
static bool s_reboot_armed;
static bool s_factory_armed;
static uint32_t s_reboot_at_ms;

__attribute__((weak)) bool app_board_factory_reset(void)
{
    return false;
}

bool web_api_defer(web_api_route_t route, const char *body, size_t len)
{
    if (s_pending) {
        return false;
    }
    if (len >= sizeof(s_body)) {
        return false;
    }
    if (body != NULL && len > 0u) {
        memcpy(s_body, body, len);
    }
    s_body[len] = '\0';
    s_len = len;
    s_route = route;
    s_pending = true;
    return true;
}

void app_deferred_request_reboot(uint32_t now_ms)
{
    s_reboot_armed = true;
    s_reboot_at_ms = now_ms + APP_DEFERRED_REBOOT_DELAY_MS;
}

void app_deferred_poll(uint32_t now_ms)
{
    if (s_pending) {
        web_api_route_t route = s_route;

        switch (route) {
        case WEB_API_POST_OTA: {
            char topic[96];
            const char *id = mqtt_client_device_id();

            if (id != NULL && id[0] != '\0') {
                (void)snprintf(topic, sizeof(topic), "petfeeder/%s/cmd/ota", id);
                app_log_info("web", "ota requested");
                ota_client_on_mqtt_message(topic, s_body, s_len);
            }
            break;
        }
        case WEB_API_POST_CALIBRATE:
            (void)app_cmd_dispatch(MQTT_ROUTE_CMD_CALIBRATE, s_body, s_len, "web");
            break;
        case WEB_API_POST_REBOOT:
            app_log_info("web", "reboot requested");
            app_deferred_request_reboot(now_ms);
            break;
        case WEB_API_POST_FACTORY_RESET:
            app_log_info("web", "factory reset requested");
            s_factory_armed = true;
            s_reboot_at_ms = now_ms + APP_DEFERRED_REBOOT_DELAY_MS;
            break;
        default:
            break;
        }
        s_pending = false;
    }

    if ((s_reboot_armed || s_factory_armed) &&
        (int32_t)(now_ms - s_reboot_at_ms) >= 0) {
        if (s_factory_armed) {
            s_factory_armed = false;
            if (app_board_factory_reset()) {
                return;     /* provision_factory_reset() reboots */
            }
        }
        s_reboot_armed = false;
        ota_slot_health_reboot();
    }
}

void app_deferred_test_reset(void)
{
    s_pending = false;
    s_reboot_armed = false;
    s_factory_armed = false;
    s_len = 0u;
}
