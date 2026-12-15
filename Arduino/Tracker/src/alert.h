#ifndef ALERT_H
#define ALERT_H

#include <stdint.h>
#include "config.h"
#include "common_types.h"

#ifdef __cplusplus
extern "C" {
#endif

//Modul alert mengatur level sinyal peringatan (warning) dan darurat (emergency)
//berdasarkan hasil evaluasi geofence (GeoResult).

typedef struct {
    uint8_t warning_active;   // 1 jika sinyal warning aktif, 0 jika nonaktif
    uint8_t emergency_active; // 1 jika sinyal emergency aktif, 0 jika nonaktif
    uint8_t warning_pin;      // nomor pin referensi dari config.h
    uint8_t emergency_pin;    // nomor pin referensi dari config.h
} AlertState;

// Menginisialisasi state alert ke kondisi aman (nonaktif).
void alert_init(AlertState *alert_state);

// Memperbarui status warning & emergency dari GeoResult.
void alert_update(AlertState *alert_state, const GeoResult *geo_result);

// Memaksa mematikan seluruh sinyal warning & emergency (misalnya saat reset/no-fix).
void alert_clear(AlertState *alert_state);

#ifdef __cplusplus
}
#endif

#endif