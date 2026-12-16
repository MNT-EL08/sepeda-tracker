/*
 * hal_pc.c - Implementasi Hardware Abstraction Layer (hal.h) untuk PC
 *            sekaligus runner simulasi end-to-end (NMEA -> CSV).
 *
 * Kompilasi cepat (atau lewat Makefile):
 *   gcc -Wall -Wextra -std=c99 -I../Arduino/Tracker/src \
 *       hal_pc.c ../Arduino/Tracker/src/main_tracker.c \
 *       ../Arduino/Tracker/src/logger.c ../Arduino/Tracker/src/protocol.c \
 *       ../Arduino/Tracker/src/memory_monitor.c -o sim_tracker
 *
 * Contoh pemakaian:
 *   ./sim_tracker --in ../data/input/cross.nmea --out ../data/output/sim_cross.csv
 */
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>

#include "hal.h"
#include "config.h"
#include "main_tracker.h"

typedef struct {
    const char *in_path;
    const char *out_path;
    uint32_t    ms_per_line;
    uint32_t    stub_epochs;
    uint8_t     pin_log;
    uint8_t     show_help;
    uint8_t     parse_error;
} SimConfig;

/* State internal HAL PC */
static FILE    *g_in_fp         = NULL;
static FILE    *g_out_fp        = NULL;
static uint32_t g_sim_ms        = 0u;
static uint32_t g_ms_per_line   = 500u; /* 2 kalimat (GGA+RMC) = 1000 ms (1 Hz) */
static uint8_t  g_eof_reached   = 0u;
static uint8_t  g_line_yield    = 0u;   /* jeda 1 siklus poll tiap akhir baris */
static uint8_t  g_last_warn_lvl = 0u;
static uint8_t  g_last_emer_lvl = 0u;
static uint8_t  g_log_pin_state = 0u;

/* ---- Implementasi Kontrak hal.h (semua bertipe void) ---------------- */

void hal_init(void) {
    if (g_in_fp == NULL) {
        g_in_fp = stdin;
    }
    if (g_out_fp == NULL) {
        g_out_fp = stdout;
    }
    g_sim_ms        = 0u;
    g_eof_reached   = 0u;
    g_last_warn_lvl = 0u;
    g_last_emer_lvl = 0u;
}

void hal_uart_read_byte(uint8_t *byte, uint8_t *got) {
    int ch;

    if (got == NULL) {
        return;
    }
    *got = 0u;

    if (byte == NULL || g_in_fp == NULL || g_eof_reached != 0u) {
        return;
    }

    /* Beri kesempatan tracker_step() mengecek timer 1 Hz setelah 1 baris selesai */
    if (g_line_yield != 0u) {
        g_line_yield = 0u;
        return;
    }

    ch = fgetc(g_in_fp);
    if (ch == EOF) {
        g_eof_reached = 1u;
        return;
    }

    *byte = (uint8_t)ch;
    *got  = 1u;

    if (ch == '\n') {
        g_sim_ms    += g_ms_per_line;
        g_line_yield = 1u;
    }
}

void hal_millis(uint32_t *ms) {
    if (ms != NULL) {
        *ms = g_sim_ms;
    }
}

void hal_log_write(const char *buf, uint16_t len) {
    if (buf == NULL || len == 0u || g_out_fp == NULL) {
        return;
    }
    (void)fwrite(buf, 1u, (size_t)len, g_out_fp);
    fflush(g_out_fp);
}

void hal_emergency_set(uint8_t level) {
    uint8_t norm = (level != 0u) ? 1u : 0u;
    if (g_log_pin_state != 0u && norm != g_last_emer_lvl) {
        fprintf(stderr, "[t=%lu ms] PIN_EMERGENCY -> %u\n",
                (unsigned long)g_sim_ms, (unsigned)norm);
    }
    g_last_emer_lvl = norm;
}

void hal_warning_set(uint8_t level) {
    uint8_t norm = (level != 0u) ? 1u : 0u;
    if (g_log_pin_state != 0u && norm != g_last_warn_lvl) {
        fprintf(stderr, "[t=%lu ms] PIN_WARNING   -> %u\n",
                (unsigned long)g_sim_ms, (unsigned)norm);
    }
    g_last_warn_lvl = norm;
}

void hal_free_ram(uint16_t *bytes) {
    if (bytes != NULL) {
        /* Sesuai spesifikasi hal.h: pada PC diisi 0xFFFF */
        *bytes = 0xFFFFu;
    }
}

/* ---- Helper CLI Runner PC (semua bertipe void) -------------------- */

static void parse_sim_args(int argc, char **argv, SimConfig *cfg) {
    int i;

    cfg->in_path     = NULL;
    cfg->out_path    = NULL;
    cfg->ms_per_line = 500u;
    cfg->stub_epochs = 0u;
    cfg->pin_log     = 0u;
    cfg->show_help   = 0u;
    cfg->parse_error = 0u;

    for (i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--help") == 0 || strcmp(argv[i], "-h") == 0) {
            cfg->show_help = 1u;
            return;
        } else if (strcmp(argv[i], "--in") == 0 && (i + 1) < argc) {
            i++;
            cfg->in_path = argv[i];
        } else if (strcmp(argv[i], "--out") == 0 && (i + 1) < argc) {
            i++;
            cfg->out_path = argv[i];
        } else if (strcmp(argv[i], "--ms-per-line") == 0 && (i + 1) < argc) {
            i++;
            cfg->ms_per_line = (uint32_t)strtoul(argv[i], NULL, 10);
        } else if (strcmp(argv[i], "--epochs") == 0 && (i + 1) < argc) {
            i++;
            cfg->stub_epochs = (uint32_t)strtoul(argv[i], NULL, 10);
        } else if (strcmp(argv[i], "--pin-log") == 0) {
            cfg->pin_log = 1u;
        } else {
            fprintf(stderr, "Argumen tidak dikenal: %s\n", argv[i]);
            cfg->parse_error = 1u;
            return;
        }
    }
}

static void print_sim_usage(const char *prog) {
    printf("Pemakaian: %s [opsi]\n"
           "  --in <file.nmea>     File input NMEA (default: stdin)\n"
           "  --out <file.csv>     File output log CSV (default: stdout)\n"
           "  --ms-per-line <ms>   Tambahan waktu simulasi per baris (default: 500)\n"
           "  --epochs <N>         Jalankan N epoch tanpa file NMEA (uji mode stub)\n"
           "  --pin-log            Tampilkan perubahan status pin WARNING/EMERGENCY\n",
           prog);
}

int main(int argc, char **argv) {
    SimConfig cfg;
    TrackerAppState app;

    parse_sim_args(argc, argv, &cfg);
    if (cfg.parse_error != 0u) {
        print_sim_usage(argv[0]);
        return 1;
    }
    if (cfg.show_help != 0u) {
        print_sim_usage(argv[0]);
        return 0;
    }

    g_ms_per_line   = cfg.ms_per_line;
    g_log_pin_state = cfg.pin_log;

    if (cfg.in_path != NULL) {
        g_in_fp = fopen(cfg.in_path, "rb");
        if (g_in_fp == NULL) {
            perror("Gagal membuka file input NMEA");
            return 1;
        }
    } else if (cfg.stub_epochs > 0u) {
        g_in_fp = NULL;
    } else {
        g_in_fp = stdin;
    }

    if (cfg.out_path != NULL) {
        g_out_fp = fopen(cfg.out_path, "wb");
        if (g_out_fp == NULL) {
            perror("Gagal membuka file output CSV");
            if (g_in_fp != NULL && g_in_fp != stdin) {
                fclose(g_in_fp);
            }
            return 1;
        }
    } else {
        g_out_fp = stdout;
    }

    tracker_init(&app);

    if (g_in_fp == NULL && cfg.stub_epochs > 0u) {
        /* Mode simulasi cepat tanpa file NMEA untuk menguji pipeline stub */
        uint32_t ep;
        for (ep = 0u; ep < cfg.stub_epochs; ep++) {
            g_sim_ms += (1000UL / (uint32_t)GPS_UPDATE_HZ);
            tracker_step(&app);
        }
    } else {
        /* Loop utama membaca byte NMEA hingga EOF */
        while (g_eof_reached == 0u) {
            tracker_step(&app);
        }
        /* Jika masih ada data fix yang belum sempat diproses pada tick terakhir,
         * majukan satu periode agar epoch tersebut ikut dicatat tanpa menambah
         * baris dummy t=0/fix=0 ketika buffer sudah kosong. */
        if ((app.current_fix.flags & (GPSF_HAVE_GGA | GPSF_HAVE_RMC)) != 0u) {
            g_sim_ms += (1000UL / (uint32_t)GPS_UPDATE_HZ);
            tracker_step(&app);
        }
    }

    mem_mon_report_summary(&app.mem_st);

    if (g_in_fp != NULL && g_in_fp != stdin) {
        fclose(g_in_fp);
    }
    if (g_out_fp != NULL && g_out_fp != stdout) {
        fclose(g_out_fp);
        fprintf(stderr, "Simulasi selesai (%lu epoch) -> %s\n",
                (unsigned long)app.epoch_count, cfg.out_path);
    }

    return 0;
}