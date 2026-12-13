#include "alert.h"
#include <stddef.h>

// Helper internal untuk menyinkronkan nilai output ke struct AlertState.
static void apply_alert_levels(AlertState *alert_state, uint8_t warn, uint8_t emerg) {
    if (alert_state == NULL) {
        return;
    }

    alert_state->warning_active = (warn != 0U) ? 1U : 0U;
    alert_state->emergency_active = (emerg != 0U) ? 1U : 0U;
    alert_state->warning_pin = (uint8_t)PIN_WARNING;
    alert_state->emergency_pin = (uint8_t)PIN_EMERGENCY;
}

void alert_init(AlertState *alert_state) {
    if (alert_state == NULL) {
        return;
    }

    alert_state->warning_pin = (uint8_t)PIN_WARNING;
    alert_state->emergency_pin = (uint8_t)PIN_EMERGENCY;
    alert_state->warning_active = 0U;
    alert_state->emergency_active = 0U;
}

void alert_update(AlertState *alert_state, const GeoResult *geo_result) {
    if (alert_state == NULL || geo_result == NULL) {
        return;
    }

    // Pastikan emergency tidak pernah aktif pada kondisi TS_NO_FIX atau TS_INIT.
    if (geo_result->state == TS_NO_FIX || geo_result->state == TS_INIT) {
        apply_alert_levels(alert_state, 0U, 0U);
        return;
    }

    uint8_t warn = (geo_result->warning != 0U) ? 1U : 0U;
    uint8_t emerg = (geo_result->emergency != 0U) ? 1U : 0U;

    apply_alert_levels(alert_state, warn, emerg);
}

void alert_clear(AlertState *alert_state) {
    apply_alert_levels(alert_state, 0U, 0U);
}