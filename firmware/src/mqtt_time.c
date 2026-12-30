/*
 * cmd/time — clock from Home Assistant — spec/30-processes/time-sync.md § Home Assistant clock
 *
 * Payload: UTC epoch seconds, plain ("1798660000") or {"epoch":1798660000}.
 */

#include "mqtt_time.h"

#include <stdlib.h>
#include <string.h>

#include "time_sync.h"

port_err_t mqtt_time_handle(const void *payload, size_t len)
{
    char buf[32];
    const char *p;
    char *end = NULL;
    long long v;

    if (payload == NULL || len == 0u || len >= sizeof(buf)) {
        return PORT_ERR_INVALID_ARG;
    }
    memcpy(buf, payload, len);
    buf[len] = '\0';
    p = strstr(buf, "\"epoch\"");
    if (p != NULL) {
        p = strchr(p, ':');
        if (p == NULL) {
            return PORT_ERR_INVALID_ARG;
        }
        p++;
    } else {
        p = buf;
    }
    while (*p == ' ') {
        p++;
    }
    v = strtoll(p, &end, 10);
    if (end == p) {
        return PORT_ERR_INVALID_ARG;
    }
    return time_sync_set_external((int64_t)v) ? PORT_OK : PORT_ERR_INVALID_ARG;
}
