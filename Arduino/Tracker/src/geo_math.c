#include "geo_math.h"
#include <stddef.h>

#define DAY_SECS 86400UL

// metode binary restoring sqrt, aman buat AVR tanpa floating point
void geo_isqrt(uint64_t n, uint32_t *out) {
    uint64_t rem = n;
    uint64_t bit = 1ULL << 62;
    uint64_t res = 0;

    if (!out) return;

    while (bit > rem) bit >>= 2;
    while (bit != 0) {
        if (rem >= res + bit) {
            rem -= res + bit;
            res = (res >> 1) + bit;
        } else {
            res >>= 1;
        }
        bit >>= 2;
    }
    *out = (uint32_t)res;
}

// aproksimasi equirectangular lokal sekitar Bandung (111 mm/u-deg lat, 110 mm/u-deg lon)
void geo_dist_cm(int32_t lat1, int32_t lon1, int32_t lat2, int32_t lon2, uint32_t *dist_cm) {
    int64_t dlat = ((int64_t)lat2 - (int64_t)lat1) * GEO_MM_PER_E6_LAT;
    int64_t dlon = ((int64_t)lon2 - (int64_t)lon1) * GEO_MM_PER_E6_LON;
    uint64_t alat, alon;
    uint32_t root = 0;

    if (!dist_cm) return;

    alat = (dlat < 0) ? (uint64_t)(-dlat) : (uint64_t)dlat;
    alon = (dlon < 0) ? (uint64_t)(-dlon) : (uint64_t)dlon;

    // kalau jarak dekat hitung dalam mm dulu baru bulatkan ke cm biar lebih presisi;
    // kalau lompatan jauh banget (>2000 km) turunkan ke cm dulu supaya kuadratnya ga overflow
    if (alat <= 2000000000ULL && alon <= 2000000000ULL) {
        geo_isqrt(alat * alat + alon * alon, &root);
        *dist_cm = (uint32_t)(((uint64_t)root + 5ULL) / 10ULL);
    } else {
        uint64_t clat = alat / 10ULL;
        uint64_t clon = alon / 10ULL;
        geo_isqrt(clat * clat + clon * clon, &root);
        *dist_cm = root;
    }
}

void geo_dt_sec(uint32_t t_prev, uint32_t t_curr, uint32_t *dt) {
    if (!dt) return;

    if (t_curr >= t_prev) {
        *dt = t_curr - t_prev;
    } else if (t_prev < DAY_SECS && t_curr < DAY_SECS && (t_prev - t_curr) > (DAY_SECS / 2UL)) {
        // ganti hari UTC (misal 23:59:59 -> 00:00:01)
        *dt = (DAY_SECS - t_prev) + t_curr;
    } else {
        // waktu mundur gara-gara glitch, anggap dt = 0
        *dt = 0;
    }
}
