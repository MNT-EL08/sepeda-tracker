#include "geofence.h"
#include <stddef.h>

// konversi selisih koordinat (skala 1e6) ke mm relatif titik referensi
static void e6_to_mm_x(int32_t lon_e6, int64_t *out_mm) {
    int64_t dlon_e6 = (int64_t)lon_e6 - (int64_t)GEO_REF_LON_E6;
    *out_mm = dlon_e6 * (int64_t)GEO_MM_PER_E6_LON;
}

static void e6_to_mm_y(int32_t lat_e6, int64_t *out_mm) {
    int64_t dlat_e6 = (int64_t)lat_e6 - (int64_t)GEO_REF_LAT_E6;
    *out_mm = dlat_e6 * (int64_t)GEO_MM_PER_E6_LAT;
}

// akar kuadrat integer (floor)
static void isqrt_u64(uint64_t val, uint64_t *out_res) {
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
    *out_res = res;
}

// batasi jarak meter ke rentang int16_t (+-32767)
static void clamp_dist_m(int64_t dist_m, int16_t *out_m) {
    if (dist_m > 32767LL) {
        *out_m = 32767;
    } else if (dist_m < -32767LL) {
        *out_m = -32767;
    } else {
        *out_m = (int16_t)dist_m;
    }
}

// cek apakah titik di dalam poligon pakai ray casting (integer)
static void point_in_polygon_e6(int32_t lat_e6, int32_t lon_e6, uint8_t *out_inside) {
    uint8_t inside = 0U;
    uint8_t n = (uint8_t)GEO_GANESHA_POINT_COUNT;
    uint8_t i;
    uint8_t j = (uint8_t)(n - 1U);

    for (i = 0U; i < n; ++i) {
        GeoPolyPoint pi;
        GeoPolyPoint pj;
        geo_poly_get_point(i, &pi);
        geo_poly_get_point(j, &pj);

        if ((pi.lat_e6 > lat_e6) != (pj.lat_e6 > lat_e6)) {
            int64_t dy = (int64_t)pj.lat_e6 - (int64_t)pi.lat_e6;
            if (dy != 0LL) {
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
    *out_inside = inside;
}

// jarak minimum titik ke semua sisi poligon (meter)
static void min_edge_distance_m(int32_t lat_e6, int32_t lon_e6, uint64_t *out_m) {
    int64_t px = 0LL;
    int64_t py = 0LL;
    uint64_t min_dist_mm = UINT64_MAX;
    uint8_t n = (uint8_t)GEO_GANESHA_POINT_COUNT;
    uint8_t i;
    uint8_t j = (uint8_t)(n - 1U);

    e6_to_mm_x(lon_e6, &px);
    e6_to_mm_y(lat_e6, &py);

    // clamp ke +-40 km biar perkalian int64 tidak overflow
    if (px > 40000000LL)  { px = 40000000LL; }
    if (px < -40000000LL) { px = -40000000LL; }
    if (py > 40000000LL)  { py = 40000000LL; }
    if (py < -40000000LL) { py = -40000000LL; }

    for (i = 0U; i < n; ++i) {
        GeoPolyPoint pi;
        GeoPolyPoint pj;
        int64_t ax = 0LL, ay = 0LL, bx = 0LL, by = 0LL;
        int64_t vx, vy, wx, wy, len2, dot;
        uint64_t dist_mm = 0ULL;

        geo_poly_get_point(j, &pj);
        geo_poly_get_point(i, &pi);

        e6_to_mm_x(pj.lon_e6, &ax);
        e6_to_mm_y(pj.lat_e6, &ay);
        e6_to_mm_x(pi.lon_e6, &bx);
        e6_to_mm_y(pi.lat_e6, &by);

        vx = bx - ax;
        vy = by - ay;
        wx = px - ax;
        wy = py - ay;

        len2 = vx * vx + vy * vy;
        dot  = wx * vx + wy * vy;

        if (len2 <= 0LL || dot <= 0LL) {
            int64_t dx = px - ax;
            int64_t dy = py - ay;
            isqrt_u64((uint64_t)(dx * dx) + (uint64_t)(dy * dy), &dist_mm);
        } else if (dot >= len2) {
            int64_t dx = px - bx;
            int64_t dy = py - by;
            isqrt_u64((uint64_t)(dx * dx) + (uint64_t)(dy * dy), &dist_mm);
        } else {
            // jarak tegak lurus = |W x V| / |V|
            int64_t cross = wx * vy - wy * vx;
            uint64_t abs_cross = (cross < 0LL) ? (uint64_t)(-cross) : (uint64_t)cross;
            uint64_t seg_len = 0ULL;
            isqrt_u64((uint64_t)len2, &seg_len);
            dist_mm = (seg_len > 0ULL) ? (abs_cross / seg_len) : 0ULL;
        }

        if (dist_mm < min_dist_mm) {
            min_dist_mm = dist_mm;
        }

        j = i;
    }

    *out_m = (min_dist_mm + 500ULL) / 1000ULL;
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
    uint8_t inside = 0U;
    uint64_t edge_m_u64 = 0ULL;
    int64_t signed_dist_m;
    int16_t dist_edge_m = 0;
    uint8_t near_boundary = 0U;

    if (state == NULL || pos == NULL || out == NULL) {
        return;
    }

    // tidak ada fix: reset status keluar, jangan picu emergency
    if ((pos->valid == 0U) || (pos->no_fix != 0U)) {
        state->state = TS_NO_FIX;
        state->outside_count = 0U;
        state->inside_count = 0U;
        state->outside_s = 0U;
        state->emergency_latched = 0U;

        write_output(state, 0U, 0U, 0, out);
        return;
    }

    point_in_polygon_e6(pos->lat_e6, pos->lon_e6, &inside);
    min_edge_distance_m(pos->lat_e6, pos->lon_e6, &edge_m_u64);
    signed_dist_m = (inside != 0U) ? (int64_t)edge_m_u64 : -(int64_t)edge_m_u64;
    clamp_dist_m(signed_dist_m, &dist_edge_m);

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
                state->state = TS_OUTSIDE_CONFIRMED;
            }
        } else {
            state->inside_count = 0U;
            state->emergency_latched = 0U;
            state->state = (near_boundary != 0U) ? TS_NEAR_BOUNDARY : TS_TRACKING_INSIDE;
        }
    } else {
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
