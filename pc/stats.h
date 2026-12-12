/*
 * stats.h - Perhitungan metrik statistik stasioner (CEP50/CEP95, std dev)
 *           dan ringkasan distribusi state geofence/warning/emergency.
 *
 * Aturan tugas:
 *  - Semua fungsi bertipe void (hasil dikembalikan lewat pointer).
 */
#ifndef STATS_H
#define STATS_H

#include <stdint.h>
#include "log_reader.h"
#include "common_types.h"

#ifdef __cplusplus
extern "C" {
#endif

#define STATS_NUM_STATES 6u

/* Metrik sebaran posisi dalam satuan meter (menggunakan skala lokal Bandung). */
typedef struct {
    uint32_t sample_count;    /* jumlah sampel valid (fix > 0) yang dihitung */
    double   mean_lat_deg;    /* rata-rata lintang (derajat) */
    double   mean_lon_deg;    /* rata-rata bujur (derajat) */
    double   std_lat_m;       /* standar deviasi utara-selatan (meter) */
    double   std_lon_m;       /* standar deviasi timur-barat (meter) */
    double   rms_2d_m;        /* akar rata-rata kuadrat galat radial 2D (meter) */
    double   cep50_m;         /* Circular Error Probable 50% (meter) */
    double   cep95_m;         /* Circular Error Probable 95% (meter) */
    double   max_err_m;       /* jarak radial maksimum dari titik rata-rata (meter) */
} SpatialSpreadStats;

/* Ringkasan menyeluruh satu sesi log untuk laporan Bab 7 & Bab 8. */
typedef struct {
    uint32_t total_records;
    uint32_t valid_fix_records;
    uint32_t no_fix_records;

    SpatialSpreadStats raw_spread;
    SpatialSpreadStats filt_spread;

    /* Distribusi state machine (indeks sesuai enum TrackerState 0..5) */
    uint32_t state_counts[STATS_NUM_STATES];
    uint32_t warning_epochs;
    uint32_t emergency_epochs;

    /* Waktu kemunculan pertama untuk analisis latensi deteksi */
    uint8_t  has_first_warning;
    uint32_t first_warning_idx;
    uint32_t first_warning_t_sec;

    uint8_t  has_first_emergency;
    uint32_t first_emergency_idx;
    uint32_t first_emergency_t_sec;

    /* Kualitas sinyal & jarak tepi polygon (pada record dengan fix > 0) */
    double   avg_sats;
    double   avg_hdop;
    int16_t  min_dist_edge_m;
    int16_t  max_dist_edge_m;
} LogStatsSummary;

/* Hitung seluruh metrik statistik dari LogDataset ke dalam LogStatsSummary. */
void stats_compute(const LogDataset *ds, LogStatsSummary *out);

/* Cetak laporan tabel perbandingan mentah vs terfilter & status ke stdout. */
void stats_print_report(const LogStatsSummary *st);

#ifdef __cplusplus
}
#endif

#endif /* STATS_H */