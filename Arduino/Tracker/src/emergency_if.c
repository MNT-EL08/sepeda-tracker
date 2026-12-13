#include "emergency_if.h"
#include <stddef.h>

void emergency_if_init(EmergencyStatus *em_status) {
    if (em_status == NULL) {
        return;
    }

    em_status->active = 0U;
    em_status->latched = 0U;
    em_status->triggered_edge = 0U;
    em_status->elapsed_outside_s = 0U;
    em_status->trigger_t_sec = 0U;
    em_status->dist_edge_m = 0;
}

void emergency_if_update(EmergencyStatus *em_status,
                         const GeoResult *geo_result,
                         uint32_t t_sec,
                         uint16_t outside_elapsed_s) {
    if (em_status == NULL || geo_result == NULL) {
        return;
    }

    // Reset edge trigger setiap siklus agar hanya bernilai 1 pada transisi baru.
    em_status->triggered_edge = 0U;
    em_status->dist_edge_m = geo_result->dist_edge_m;

    // Emergency tidak pernah aktif saat NO_FIX atau INIT.
    if (geo_result->state == TS_NO_FIX || geo_result->state == TS_INIT) {
        em_status->active = 0U;
        em_status->latched = 0U;
        em_status->elapsed_outside_s = 0U;
        return;
    }

    uint8_t next_active = (geo_result->emergency != 0U) ? 1U : 0U;

    if (next_active != 0U) {
        if (em_status->active == 0U) {
            em_status->triggered_edge = 1U;
            em_status->trigger_t_sec = t_sec;
        }
        em_status->active = 1U;
        em_status->latched = 1U;
        em_status->elapsed_outside_s = outside_elapsed_s;
    } else {
        em_status->active = 0U;
        em_status->elapsed_outside_s = 0U;
        if (geo_result->state != TS_OUTSIDE_CONFIRMED) {
            em_status->latched = 0U;
        }
    }
}

void emergency_if_reset(EmergencyStatus *em_status) {
    emergency_if_init(em_status);
}