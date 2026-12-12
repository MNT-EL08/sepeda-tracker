#ifndef GEO_MATH_H
#define GEO_MATH_H

#include <stdint.h>
#include "common_types.h"

#ifdef __cplusplus
extern "C" {
#endif

// akar kuadrat integer 64-bit biar ga perlu float/math.h
void geo_isqrt(uint64_t n, uint32_t *out);

// hitung jarak antar dua titik (lat/lon dalam 1e-6 derajat) hasil dalam cm
void geo_dist_cm(int32_t lat1, int32_t lon1, int32_t lat2, int32_t lon2, uint32_t *dist_cm);

// selisih waktu maju dalam detik (handle lewat tengah malam 86400 -> 0)
void geo_dt_sec(uint32_t t_prev, uint32_t t_curr, uint32_t *dt);

#ifdef __cplusplus
}
#endif

#endif
