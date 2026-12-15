/*
 * plot_export.h - Ekspor visualisasi spatial lintasan GPS (mentah vs terfilter),
 *                 batas polygon kampus, dan titik warning/emergency ke SVG & gnuplot.
 *
 * Aturan tugas:
 *  - Semua fungsi bertipe void (hasil dikembalikan lewat pointer).
 */
#ifndef PLOT_EXPORT_H
#define PLOT_EXPORT_H

#include <stdint.h>
#include "config.h"
#include "log_reader.h"
#include "stats.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Representasi polygon batas wilayah kampus dalam mikro-derajat (e6). */
typedef struct {
    int32_t lat_e6[POLY_MAX_POINTS];
    int32_t lon_e6[POLY_MAX_POINTS];
    uint8_t count;
    uint8_t is_default; /* 1 jika memakai polygon default sekitar GEO_REF */
} PlotPolygon;

/* Isi PlotPolygon dengan kotak batas bawaan di sekitar GEO_REF_LAT_E6 / GEO_REF_LON_E6
 * (dipakai jika file polygon dari Anggota C belum tersedia). */
void plot_poly_init_default(PlotPolygon *poly);

/* Muat titik polygon dari file CSV/teks (format tiap baris: "lat,lon" dalam
 * mikro-derajat e6 atau derajat desimal; baris '#' dan header diabaikan).
 * Jika gagal membuka file atau titik < 3, otomatis fallback ke polygon default
 * dan *ok diisi 0 (1 jika berhasil memuat dari file). */
void plot_poly_load_file(const char *path, PlotPolygon *poly, uint8_t *ok);

/* Ekspor plot spatial lengkap ke berkas SVG mandiri (.svg).
 * Parameter stats boleh NULL jika ringkasan statistik tidak ingin ditampilkan. */
void plot_export_svg(const char *svg_path,
                     const LogDataset *ds,
                     const LogStatsSummary *stats,
                     const PlotPolygon *poly,
                     uint8_t *ok);

/* Ekspor berkas data (.dat) dan skrip gnuplot (.gp) untuk visualisasi alternatif. */
void plot_export_gnuplot(const char *gp_path,
                         const char *dat_prefix,
                         const LogDataset *ds,
                         const PlotPolygon *poly,
                         uint8_t *ok);

#ifdef __cplusplus
}
#endif

#endif /* PLOT_EXPORT_H */