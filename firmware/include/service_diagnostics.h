#ifndef PARCELSENSE_SERVICE_DIAGNOSTICS_H
#define PARCELSENSE_SERVICE_DIAGNOSTICS_H

#include <stdbool.h>
#include <stdint.h>

/* Service-mode inventory for the board modules that are not part of the
 * real-time handling path. Initialized once by BoardTask before the UI loop. */
typedef enum {
    SERVICE_STATE_UNKNOWN = 0,
    SERVICE_STATE_READY,
    SERVICE_STATE_ABSENT,
    SERVICE_STATE_FAULT,
    SERVICE_STATE_PRIOR,
    SERVICE_STATE_UNSET,
    SERVICE_STATE_NO_CARD
} ServiceState;

typedef struct {
    ServiceState rw007;
    ServiceState es8388;
    ServiceState rtc;
    ServiceState flash;
    ServiceState sd;
    uint8_t flash_manufacturer;
    uint8_t flash_memory_type;
    uint8_t flash_capacity;
    uint8_t rtc_hour;
    uint8_t rtc_minute;
} ServiceDiagnostics;

extern volatile ServiceDiagnostics g_service_diagnostics;

void service_diagnostics_init(void);
const char *service_state_text(ServiceState state);

#endif
