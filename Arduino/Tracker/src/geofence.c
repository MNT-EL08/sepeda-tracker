#include "geofence.h"
#include <stddef.h>

// Konversi selisih koordinat skala 1e6 ke milimeter relatif terhadap titik referensi
static int64_t e6_to_mm_x(int32_t lon_e6) {
    int64_t dlon_e6 = (int64_t)lon_e6 - (int64_t)GEO_REF_LON_E6;
    return dlon_e6 * (int64_t)GEO_MM_PER_E6_LON;
}

static int64_t e6_to_mm_y(int32_t lat_e6) {
    int64_t dlat_e6 = (int64_t)lat_e6 - (int64_t)GEO_REF_LAT_E6;
    return dlat_e6 * (int64_t)GEO_MM_PER_E6_LAT;
}

//Akar kuadrat integer (floor) untuk bilangan non-negatif
static uint64_t isqrt_u64(uint64_t val) {
    uint64_t res = 0ULL;
    uint64_t bit = 1ULL << 62;

    while (bit > val) {
        bit >>= 2;
    }
    while (bit != 0ULL) {
        if (val >= res + bit) {
            val -= res + bit;
            res = (res >> 1) + bit;
        } else {
            res >>= 1;
        }
        bit >>= 2;
    }
    return res;
}

// Jenuhkan jarak meter ke rentang int16_t (+-32767) 
static int16_t clamp_dist_m(int64_t dist_m) {
    if (dist_m > 32767LL) {
        return 32767;
    }
    if (dist_m < -32767LL) {
        return -32767;
    }
    return (int16_t)dist_m;
}

//Cek titik di dalam poligon menggunakan ray casting (koordinat skala 1e6)
static uint8_t point_in_polygon_e6(int32_t lat_e6, int32_t lon_e6) {
    uint8_t inside = 0U;
    uint8_t n = (uint8_t)GEO_GANESHA_POINT_COUNT;
    uint8_t i;
    uint8_t j = (uint8_t)(n - 1U);

    for (i = 0U; i < n; ++i) {
        GeoPolyPoint pi;
        GeoPolyPoint pj;
        geo_poly_get_point(i, &pi);
        geo_poly_get_point(j, &pj);

        uint8_t cond_y = ((pi.lat_e6 > lat_e6) != (pj.lat_e6 > lat_e6)) ? 1U : 0U;
        if (cond_y != 0U) {
            int64_t dy = (int64_t)pj.lat_e6 - (int64_t)pi.lat_e6;
            if (dy != 0LL) {
                // Bandingkan lon_e6 dengan perpotongan x tanpa pembagian float
                int64_t num = ((int64_t)pj.lon_e6 - (int64_t)pi.lon_e6) *
                              ((int64_t)lat_e6 - (int64_t)pi.lat_e6);
                int64_t lhs = ((int64_t)lon_e6 - (int64_t)pi.lon_e6) * dy;

                if (dy > 0LL) {
                    if (lhs < num) {
                        inside = (uint8_t)(inside ^ 1U);
                    }
                } else {
                    if (lhs > num) {
                        inside = (uint8_t)(inside ^ 1U);
                    }
                }
            }
        }
        j = i;
    }
    return inside;
}

// Jarak minimum titik ke seluruh sisi poligon dalam meter (bilangan bulat positif)
static uint64_t min_edge_distance_m(int32_t lat_e6, int32_t lon_e6) {
    int64_t px = e6_to_mm_x(lon_e6);
    int64_t py = e6_to_mm_y(lat_e6);
    uint64_t min_dist2_mm2 = UINT64_MAX;
    uint8_t n = (uint8_t)GEO_GANESHA_POINT_COUNT;
    uint8_t i;
    uint8_t j = (uint8_t)(n - 1U);

    for (i = 0U; i < n; ++i) {
        GeoPolyPoint pi;
        GeoPolyPoint pj;
        geo_poly_get_point(j, &pj);
        geo_poly_get_point(i, &pi);

        int64_t ax = e6_to_mm_x(pj.lon_e6);
        int64_t ay = e6_to_mm_y(pj.lat_e6);
        int64_t bx = e6_to_mm_x(pi.lon_e6);
        int64_t by = e6_to_mm_y(pi.lat_e6);

        int64_t vx = bx - ax;
        int64_t vy = by - ay;
        int64_t wx = px - ax;
        int64_t wy = py - ay;

        //Proyeksi titik P ke segmen AB (dalam satuan mm^2) 
        __extension__ typedef __int128 i128_t;
        i128_t len2 = (i128_t)vx * (i128_t)vx + (i128_t)vy * (i128_t)vy;
        i128_t dot = (i128_t)wx * (i128_t)vx + (i128_t)wy * (i128_t)vy;

        i128_t dx;
        i128_t dy;
        if (len2 <= 0 || dot <= 0) {
            dx = (i128_t)px - (i128_t)ax;
            dy = (i128_t)py - (i128_t)ay;
        } else if (dot >= len2) {
            dx = (i128_t)px - (i128_t)bx;
            dy = (i128_t)py - (i128_t)by;
        } else {
            // Titik terdekat pada segmen: A + (dot / len2) * V 
            i128_t proj_x = (i128_t)ax * len2 + dot * (i128_t)vx;
            i128_t proj_y = (i128_t)ay * len2 + dot * (i128_t)vy;
            dx = (i128_t)px * len2 - proj_x;
            dy = (i128_t)py * len2 - proj_y;

            // Jarak^2 = (dx^2 + dy^2) / len2^2 
            i128_t num2 = dx * dx + dy * dy;
            i128_t denom2 = len2 * len2;
            uint64_t dist2_mm2 = (uint64_t)(num2 / denom2);
            if (dist2_mm2 < min_dist2_mm2) {
                min_dist2_mm2 = dist2_mm2;
            }
            j = i;
            continue;
        }

        uint64_t dist2_mm2 = (uint64_t)(dx * dx + dy * dy);
        if (dist2_mm2 < min_dist2_mm2) {
            min_dist2_mm2 = dist2_mm2;
        }

        j = i;
    }

    uint64_t dist_mm = isqrt_u64(min_dist2_mm2);
    return (dist_mm + 500ULL) / 1000ULL;
}

static void write_output(const GeoState *state,
                         uint8_t inside,
                         uint8_t near_boundary,
                         int16_t dist_edge_m,
                         GeoResult *out) {
    out->inside = inside;
    out->near_boundary = near_boundary;
    out->dist_edge_m = dist_edge_m;
    out->state = state->state;

    if (state->state == TS_OUTSIDE_CONFIRMED) {
        out->warning = 1U;
        out->emergency = state->emergency_latched ? 1U : 0U;
    } else {
        out->warning = 0U;
        out->emergency = 0U;
    }
}

void geofence_init(GeoState *state) {
    if (state == NULL) {
        return;
    }
    state->state = TS_INIT;
    state->outside_count = 0U;
    state->inside_count = 0U;
    state->outside_s = 0U;
    state->emergency_latched = 0U;
}

void geofence_update(GeoState *state,
                     const FilteredPos *pos,
                     uint16_t dt_s,
                     GeoResult *out) {
    if (state == NULL || pos == NULL || out == NULL) {
        return;
    }

    //Kondisi tidak ada fix / posisi belum valid: tidak memicu emergency 
    if ((pos->valid == 0U) || (pos->no_fix != 0U)) {
        state->state = TS_NO_FIX;
        state->outside_count = 0U;
        state->inside_count = 0U;
        state->outside_s = 0U;
        state->emergency_latched = 0U;

        write_output(state, 0U, 0U, 0, out);
        return;
    }

    uint8_t inside = point_in_polygon_e6(pos->lat_e6, pos->lon_e6);
    uint64_t edge_m_u64 = min_edge_distance_m(pos->lat_e6, pos->lon_e6);
    int64_t signed_dist_m = (inside != 0U) ? (int64_t)edge_m_u64 : -(int64_t)edge_m_u64;
    int16_t dist_edge_m = clamp_dist_m(signed_dist_m);

    uint8_t near_boundary = 0U;
    if ((inside != 0U) && (edge_m_u64 <= (uint64_t)GEO_MARGIN_M)) {
        near_boundary = 1U;
    }

    if (inside != 0U) {
        state->outside_count = 0U;
        state->outside_s = 0U;

        if (state->state == TS_OUTSIDE_CONFIRMED || state->state == TS_OUTSIDE_PENDING) {
            if (state->inside_count < 255U) {
                state->inside_count++;
            }
            if (state->inside_count >= (uint8_t)N_INSIDE_CONFIRM) {
                state->emergency_latched = 0U;
                state->inside_count = 0U;
                state->state = (near_boundary != 0U) ? TS_NEAR_BOUNDARY : TS_TRACKING_INSIDE;
            } else {
                // Tetap di OUTSIDE_CONFIRMED sampai konfirmasi masuk terpenuhi 
                state->state = TS_OUTSIDE_CONFIRMED;
            }
        } else {
            state->inside_count = 0U;
            state->emergency_latched = 0U;
            state->state = (near_boundary != 0U) ? TS_NEAR_BOUNDARY : TS_TRACKING_INSIDE;
        }
    } else {
        // Posisi berada di luar poligon
        state->inside_count = 0U;

        if (state->state == TS_OUTSIDE_CONFIRMED) {
            uint32_t next_s = (uint32_t)state->outside_s + (uint32_t)dt_s;
            state->outside_s = (next_s > 65535U) ? 65535U : (uint16_t)next_s;

            if ((uint32_t)state->outside_s >= (uint32_t)EMERGENCY_DELAY_S) {
                state->emergency_latched = 1U;
            }
        } else {
            if (state->outside_count < 255U) {
                state->outside_count++;
            }
            if (state->outside_count >= (uint8_t)N_OUTSIDE_CONFIRM) {
                state->state = TS_OUTSIDE_CONFIRMED;
                state->outside_s = 0U;
                if (EMERGENCY_DELAY_S == 0) {
                    state->emergency_latched = 1U;
                }
            } else {
                state->state = TS_OUTSIDE_PENDING;
            }
        }
    }

    write_output(state, inside, near_boundary, dist_edge_m, out);
}