/*
 * Slot health confirm after bank swap — spec/30-processes/ota-flow.md
 */

#ifndef OTA_SLOT_HEALTH_H
#define OTA_SLOT_HEALTH_H

#include <stdbool.h>
#include <stdint.h>

void ota_slot_health_on_boot(void);
uint32_t ota_slot_health_poll_ms(void);
void ota_slot_health_on_mqtt_connected(void);

/* Hooks (weak defaults): strike reboot and whether rebooting is safe now. */
void ota_slot_health_reboot(void);
bool ota_slot_health_can_reboot(void);

#endif /* OTA_SLOT_HEALTH_H */
