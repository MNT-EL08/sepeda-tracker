#ifndef EMERGENCY_IF_H
#define EMERGENCY_IF_H

#include <stdint.h>
#include "config.h"
#include "common_types.h"

#ifdef __cplusplus
extern "C" {
#endif

//Antarmuka status & pemicu kondisi emergency (emergency_if) untuk subsistem C.

typedef struct {
    uint8_t  active;           // 1 jika kondisi emergency sedang aktif, 0 jika tidak
    uint8_t  latched;          // 1 jika tertahan sampai kembali masuk sesuai N_INSIDE_CONFIRM
    uint8_t  triggered_edge;   // 1 pada satu siklus saat transisi 0 -> 1 terjadi
    uint16_t elapsed_outside_s;// durasi detik di status OUTSIDE_CONFIRMED saat eskalasi
    uint32_t trigger_t_sec;    // timestamp t_sec saat emergency pertama kali aktif
    int16_t  dist_edge_m;      // jarak ke tepi poligon (meter) saat pembaruan terakhir
} EmergencyStatus;

// Menginisialisasi status antarmuka emergency ke kondisi tidak aktif.
void emergency_if_init(EmergencyStatus *em_status);

// Memperbarui status emergency berdasarkan GeoResult dan timestamp epoch (t_sec).
void emergency_if_update(EmergencyStatus *em_status,
                         const GeoResult *geo_result,
                         uint32_t t_sec,
                         uint16_t outside_elapsed_s);

// Mereset status emergency ke kondisi aman/tidak aktif.
void emergency_if_reset(EmergencyStatus *em_status);

#ifdef __cplusplus
}
#endif

#endif