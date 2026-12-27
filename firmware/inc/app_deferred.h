/*
 * Commands handed from the httpd task to the app task — spec/30-processes/web-ui.md
 */

#ifndef APP_DEFERRED_H
#define APP_DEFERRED_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "web_api.h"

void app_deferred_poll(uint32_t now_ms);
void app_deferred_request_reboot(uint32_t now_ms);
/* Board hook: erase config and reboot into provisioning. Weak false on host. */
bool app_board_factory_reset(void);
void app_deferred_test_reset(void);

#endif /* APP_DEFERRED_H */
