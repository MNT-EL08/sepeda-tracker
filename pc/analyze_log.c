/*
 * analyze_log.c - Program CLI utama analisis log CSV dan ekspor plot spatial.
 *
 * Menggabungkan pipeline:
 *   log_reader (parsing toleran baris rusak) -> stats (CEP50/CEP95 & state)
 *   -> plot_export (grafik SVG mandiri / skrip gnuplot).
 *
 * Contoh pemakaian:
 *   ./analyze_log --in ../data/output/run1.csv --svg ../data/output/run1.svg
 *   ./analyze_log ../data/output/run1.csv --poly ../data/polygon/ganesha.csv --svg plot.svg
 */
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>

#include "log_reader.h"
#include "stats.h"
#include "plot_export.h"

typedef struct {
    const char *in_path;
    const char *poly_path;
    const char *svg_path;
    const char *gp_path;
    uint8_t     show_help;
    uint8_t     parse_error;
} AnalyzeConfig;

/* ---- Helper CLI (semua bertipe void sesuai aturan tugas) ----------- */

static void parse_analyze_args(int argc, char **argv, AnalyzeConfig *cfg) {
    int i;

    cfg->in_path     = NULL;
    cfg->poly_path   = NULL;
    cfg->svg_path    = NULL;
    cfg->gp_path     = NULL;
    cfg->show_help   = 0u;
    cfg->parse_error = 0u;

    for (i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--help") == 0 || strcmp(argv[i], "-h") == 0) {
            cfg->show_help = 1u;
            return;
        } else if (strcmp(argv[i], "--in") == 0 && (i + 1) < argc) {
            i++;
            cfg->in_path = argv[i];
        } else if (strcmp(argv[i], "--poly") == 0 && (i + 1) < argc) {
            i++;
            cfg->poly_path = argv[i];
        } else if (strcmp(argv[i], "--svg") == 0 && (i + 1) < argc) {
            i++;
            cfg->svg_path = argv[i];
        } else if (strcmp(argv[i], "--gp") == 0 && (i + 1) < argc) {
            i++;
            cfg->gp_path = argv[i];
        } else if (argv[i][0] != '-' && cfg->in_path == NULL) {
            /* Mendukung argumen posisional pertama sebagai path CSV */
            cfg->in_path = argv[i];
        } else {
            fprintf(stderr, "Argumen tidak valid: %s\n", argv[i]);
            cfg->parse_error = 1u;
            return;
        }
    }

    if (cfg->in_path == NULL) {
        fprintf(stderr, "Error: file input CSV wajib diisi (--in <file.csv>).\n");
        cfg->parse_error = 1u;
    }
}

static void derive_dat_prefix(const char *gp_path,
                              char *prefix_out,
                              uint16_t cap) {
    size_t len;

    if (prefix_out == NULL || cap == 0u) {
        return;
    }
    prefix_out[0] = '\0';

    if (gp_path == NULL) {
        return;
    }

    snprintf(prefix_out, (size_t)cap, "%s", gp_path);
    len = strlen(prefix_out);

    /* Hapus ekstensi ".gp" jika ada agar nama file .dat rapi */
    if (len > 3u && strcmp(&prefix_out[len - 3u], ".gp") == 0) {
        prefix_out[len - 3u] = '\0';
    }
}

static void print_analyze_usage(const char *prog) {
    printf("Pemakaian: %s --in <file.csv> [opsi]\n"
           "  --in   <file.csv>      File log CSV hasil rekaman/simulasi (wajib)\n"
           "  --poly <polygon.csv>   File koordinat batas kampus (opsional)\n"
           "  --svg  <output.svg>    Ekspor plot spatial ke SVG mandiri (opsional)\n"
           "  --gp   <output.gp>     Ekspor file .dat dan skrip gnuplot (opsional)\n",
           prog);
}

int main(int argc, char **argv) {
    AnalyzeConfig cfg;
    LogDataset ds;
    LogStatsSummary stats;
    PlotPolygon poly;
    uint8_t ok = 0u;

    parse_analyze_args(argc, argv, &cfg);
    if (cfg.parse_error != 0u) {
        print_analyze_usage(argv[0]);
        return 1;
    }
    if (cfg.show_help != 0u) {
        print_analyze_usage(argv[0]);
        return 0;
    }

    log_dataset_init(&ds);
    log_reader_load_file(cfg.in_path, &ds, &ok);
    if (ok == 0u) {
        fprintf(stderr, "Gagal membuka atau membaca file log: %s\n", cfg.in_path);
        log_dataset_free(&ds);
        return 1;
    }

    log_reader_print_summary(&ds);

    stats_compute(&ds, &stats);
    stats_print_report(&stats);

    if (cfg.svg_path != NULL || cfg.gp_path != NULL) {
        uint8_t poly_ok = 0u;
        if (cfg.poly_path != NULL) {
            plot_poly_load_file(cfg.poly_path, &poly, &poly_ok);
            if (poly_ok == 0u) {
                fprintf(stderr,
                        "Peringatan: gagal memuat '%s', memakai polygon default.\n",
                        cfg.poly_path);
            }
        } else {
            plot_poly_init_default(&poly);
        }
    }

    if (cfg.svg_path != NULL) {
        uint8_t svg_ok = 0u;
        plot_export_svg(cfg.svg_path, &ds, &stats, &poly, &svg_ok);
        if (svg_ok != 0u) {
            printf("\nPlot SVG berhasil disimpan ke: %s\n", cfg.svg_path);
        } else {
            fprintf(stderr, "\nGagal menulis plot SVG ke: %s\n", cfg.svg_path);
        }
    }

    if (cfg.gp_path != NULL) {
        char prefix[224];
        uint8_t gp_ok = 0u;
        derive_dat_prefix(cfg.gp_path, prefix, (uint16_t)sizeof(prefix));
        plot_export_gnuplot(cfg.gp_path, prefix, &ds, &poly, &gp_ok);
        if (gp_ok != 0u) {
            printf("Skrip gnuplot berhasil disimpan ke: %s (prefix data: %s_*.dat)\n",
                   cfg.gp_path, prefix);
        } else {
            fprintf(stderr, "Gagal menulis skrip gnuplot ke: %s\n", cfg.gp_path);
        }
    }

    log_dataset_free(&ds);
    return 0;
}