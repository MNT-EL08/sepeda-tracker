/*
 * stats.c - Implementasi perhitungan statistik evaluasi log di sisi PC.
 */
#include "stats.h"
#include "config.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

/* ---- Helper Internal (semua bertipe void sesuai aturan tugas) ----- */

/* Pengurutan array double menaik (Shell sort, O(N^1.3), bertipe void) */
static void sort_doubles_asc(double *arr, uint32_t n) {
    uint32_t gap;
    uint32_t i;
    uint32_t j;

    if (arr == NULL || n < 2u) {
        return;
    }

    for (gap = n / 2u; gap > 0u; gap /= 2u) {
        for (i = gap; i < n; i++) {
            double temp = arr[i];
            j = i;
            while (j >= gap && arr[j - gap] > temp) {
                arr[j] = arr[j - gap];
                j -= gap;
            }
            arr[j] = temp;
        }
    }
}

/* Ambil nilai persentil p (0.0 .. 100.0) dengan interpolasi linear */
static void percentile_sorted(const double *sorted,
                              uint32_t n,
                              double pct,
                              double *out_val) {
    double pos;
    uint32_t idx_lo;
    uint32_t idx_hi;
    double frac;

    if (out_val == NULL) {
        return;
    }
    if (sorted == NULL || n == 0u) {
        *out_val = 0.0;
        return;
    }
    if (n == 1u) {
        *out_val = sorted[0];
        return;
    }

    if (pct <= 0.0) {
        *out_val = sorted[0];
        return;
    }
    if (pct >= 100.0) {
        *out_val = sorted[n - 1u];
        return;
    }

    pos    = (pct / 100.0) * (double)(n - 1u);
    idx_lo = (uint32_t)pos;
    idx_hi = idx_lo + 1u;
    if (idx_hi >= n) {
        idx_hi = n - 1u;
    }
    frac = pos - (double)idx_lo;

    *out_val = sorted[idx_lo] + frac * (sorted[idx_hi] - sorted[idx_lo]);
}

/* Hitung sebaran spasial untuk array koordinat e6 yang sudah tersaring (fix > 0) */
static void compute_spread_from_arrays(const int32_t *lat_e6,
                                       const int32_t *lon_e6,
                                       uint32_t n,
                                       SpatialSpreadStats *out) {
    const double m_per_e6_lat = (double)GEO_MM_PER_E6_LAT / 1000.0;
    const double m_per_e6_lon = (double)GEO_MM_PER_E6_LON / 1000.0;
    double sum_lat = 0.0;
    double sum_lon = 0.0;
    double mean_lat_e6;
    double mean_lon_e6;
    double sum_sq_lat = 0.0;
    double sum_sq_lon = 0.0;
    double max_r = 0.0;
    double *radii = NULL;
    uint32_t i;

    if (out == NULL) {
        return;
    }
    memset(out, 0, sizeof(*out));
    out->sample_count = n;

    if (lat_e6 == NULL || lon_e6 == NULL || n == 0u) {
        return;
    }

    for (i = 0u; i < n; i++) {
        sum_lat += (double)lat_e6[i];
        sum_lon += (double)lon_e6[i];
    }

    mean_lat_e6 = sum_lat / (double)n;
    mean_lon_e6 = sum_lon / (double)n;

    out->mean_lat_deg = mean_lat_e6 / 1e6;
    out->mean_lon_deg = mean_lon_e6 / 1e6;

    radii = (double *)malloc((size_t)n * sizeof(double));
    if (radii == NULL) {
        return;
    }

    for (i = 0u; i < n; i++) {
        double d_north_m = ((double)lat_e6[i] - mean_lat_e6) * m_per_e6_lat;
        double d_east_m  = ((double)lon_e6[i] - mean_lon_e6) * m_per_e6_lon;
        double r_m       = sqrt((d_north_m * d_north_m) + (d_east_m * d_east_m));

        sum_sq_lat += d_north_m * d_north_m;
        sum_sq_lon += d_east_m * d_east_m;
        radii[i]    = r_m;

        if (r_m > max_r) {
            max_r = r_m;
        }
    }

    if (n > 1u) {
        out->std_lat_m = sqrt(sum_sq_lat / (double)(n - 1u));
        out->std_lon_m = sqrt(sum_sq_lon / (double)(n - 1u));
    } else {
        out->std_lat_m = 0.0;
        out->std_lon_m = 0.0;
    }

    out->rms_2d_m  = sqrt((sum_sq_lat + sum_sq_lon) / (double)n);
    out->max_err_m = max_r;

    sort_doubles_asc(radii, n);
    percentile_sorted(radii, n, 50.0, &out->cep50_m);
    percentile_sorted(radii, n, 95.0, &out->cep95_m);

    free(radii);
}

static void state_to_label(uint8_t state, const char **label_out) {
    if (label_out == NULL) {
        return;
    }
    switch (state) {
        case TS_INIT:              *label_out = "TS_INIT"; break;
        case TS_NO_FIX:            *label_out = "TS_NO_FIX"; break;
        case TS_TRACKING_INSIDE:   *label_out = "TS_TRACKING_INSIDE"; break;
        case TS_NEAR_BOUNDARY:     *label_out = "TS_NEAR_BOUNDARY"; break;
        case TS_OUTSIDE_PENDING:   *label_out = "TS_OUTSIDE_PENDING"; break;
        case TS_OUTSIDE_CONFIRMED: *label_out = "TS_OUTSIDE_CONFIRMED"; break;
        default:                   *label_out = "UNKNOWN"; break;
    }
}

/* ---- API Publik --------------------------------------------------- */

void stats_compute(const LogDataset *ds, LogStatsSummary *out) {
    uint32_t i;
    uint32_t valid_n = 0u;
    int32_t *raw_lat = NULL;
    int32_t *raw_lon = NULL;
    int32_t *filt_lat = NULL;
    int32_t *filt_lon = NULL;
    uint64_t sum_sats = 0ULL;
    uint64_t sum_hdop = 0ULL;
    uint8_t dist_init = 0u;

    if (out == NULL) {
        return;
    }
    memset(out, 0, sizeof(*out));

    if (ds == NULL || ds->records == NULL || ds->count == 0u) {
        return;
    }

    out->total_records = ds->count;

    raw_lat  = (int32_t *)malloc((size_t)ds->count * sizeof(int32_t));
    raw_lon  = (int32_t *)malloc((size_t)ds->count * sizeof(int32_t));
    filt_lat = (int32_t *)malloc((size_t)ds->count * sizeof(int32_t));
    filt_lon = (int32_t *)malloc((size_t)ds->count * sizeof(int32_t));

    if (raw_lat == NULL || raw_lon == NULL || filt_lat == NULL || filt_lon == NULL) {
        free(raw_lat);
        free(raw_lon);
        free(filt_lat);
        free(filt_lon);
        return;
    }

    for (i = 0u; i < ds->count; i++) {
        const LogRecord *r = &ds->records[i];

        if (r->state < STATS_NUM_STATES) {
            out->state_counts[r->state]++;
        }

        if (r->warning != 0u) {
            out->warning_epochs++;
            if (out->has_first_warning == 0u) {
                out->has_first_warning   = 1u;
                out->first_warning_idx   = i;
                out->first_warning_t_sec = r->t_sec;
            }
        }

        if (r->emergency != 0u) {
            out->emergency_epochs++;
            if (out->has_first_emergency == 0u) {
                out->has_first_emergency   = 1u;
                out->first_emergency_idx   = i;
                out->first_emergency_t_sec = r->t_sec;
            }
        }

        if (r->fix > 0u) {
            raw_lat[valid_n]  = r->lat_raw_e6;
            raw_lon[valid_n]  = r->lon_raw_e6;
            filt_lat[valid_n] = r->lat_filt_e6;
            filt_lon[valid_n] = r->lon_filt_e6;
            valid_n++;

            sum_sats += (uint64_t)r->sats;
            sum_hdop += (uint64_t)r->hdop_x10;

            if (dist_init == 0u) {
                out->min_dist_edge_m = r->dist_edge_m;
                out->max_dist_edge_m = r->dist_edge_m;
                dist_init = 1u;
            } else {
                if (r->dist_edge_m < out->min_dist_edge_m) {
                    out->min_dist_edge_m = r->dist_edge_m;
                }
                if (r->dist_edge_m > out->max_dist_edge_m) {
                    out->max_dist_edge_m = r->dist_edge_m;
                }
            }
        } else {
            out->no_fix_records++;
        }
    }

    out->valid_fix_records = valid_n;

    if (valid_n > 0u) {
        out->avg_sats = (double)sum_sats / (double)valid_n;
        out->avg_hdop = ((double)sum_hdop / (double)valid_n) / 10.0;
    }

    compute_spread_from_arrays(raw_lat, raw_lon, valid_n, &out->raw_spread);
    compute_spread_from_arrays(filt_lat, filt_lon, valid_n, &out->filt_spread);

    free(raw_lat);
    free(raw_lon);
    free(filt_lat);
    free(filt_lon);
}

void stats_print_report(const LogStatsSummary *st) {
    uint8_t s;

    if (st == NULL) {
        return;
    }

    printf("\n=== Evaluasi Kualitas Posisi (Mentah vs Terfilter) ===\n");
    printf("Total record: %lu | Fix valid: %lu | No-fix: %lu\n",
           (unsigned long)st->total_records,
           (unsigned long)st->valid_fix_records,
           (unsigned long)st->no_fix_records);

    if (st->valid_fix_records > 0u) {
        printf("Rata-rata satelit: %.1f | Rata-rata HDOP: %.2f | Jarak tepi: %d .. %d m\n",
               st->avg_sats, st->avg_hdop,
               (int)st->min_dist_edge_m, (int)st->max_dist_edge_m);
        printf("Titik rata-rata terfilter: %.6f, %.6f\n\n",
               st->filt_spread.mean_lat_deg, st->filt_spread.mean_lon_deg);

        printf("%-22s | %10s | %10s\n", "Metrik (meter)", "Mentah", "Terfilter");
        printf("-----------------------+------------+-----------\n");
        printf("%-22s | %10.2f | %10.2f\n", "Std Dev Lintang (N-S)",
               st->raw_spread.std_lat_m, st->filt_spread.std_lat_m);
        printf("%-22s | %10.2f | %10.2f\n", "Std Dev Bujur (E-W)",
               st->raw_spread.std_lon_m, st->filt_spread.std_lon_m);
        printf("%-22s | %10.2f | %10.2f\n", "RMS Error 2D",
               st->raw_spread.rms_2d_m, st->filt_spread.rms_2d_m);
        printf("%-22s | %10.2f | %10.2f\n", "CEP50 (50% radius)",
               st->raw_spread.cep50_m, st->filt_spread.cep50_m);
        printf("%-22s | %10.2f | %10.2f\n", "CEP95 (95% radius)",
               st->raw_spread.cep95_m, st->filt_spread.cep95_m);
        printf("%-22s | %10.2f | %10.2f\n", "Jarak Maksimum",
               st->raw_spread.max_err_m, st->filt_spread.max_err_m);
    }

    printf("\n=== Distribusi State Geofence & Alert ===\n");
    for (s = 0u; s < STATS_NUM_STATES; s++) {
        const char *lbl = "";
        state_to_label(s, &lbl);
        printf("  %-22s : %lu epoch\n", lbl, (unsigned long)st->state_counts[s]);
    }
    printf("Total epoch WARNING   : %lu", (unsigned long)st->warning_epochs);
    if (st->has_first_warning != 0u) {
        printf(" (pertama pada idx=%lu, t=%lu s)",
               (unsigned long)st->first_warning_idx,
               (unsigned long)st->first_warning_t_sec);
    }
    printf("\n");

    printf("Total epoch EMERGENCY : %lu", (unsigned long)st->emergency_epochs);
    if (st->has_first_emergency != 0u) {
        printf(" (pertama pada idx=%lu, t=%lu s)",
               (unsigned long)st->first_emergency_idx,
               (unsigned long)st->first_emergency_t_sec);
    }
    printf("\n");
}