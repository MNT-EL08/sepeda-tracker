/*
 * synth_gen.c - Generator data uji sintetis (NMEA $GPGGA/$GPRMC dan log CSV).
 *
 * Kompilasi cepat (atau lewat Makefile):
 *   gcc -Wall -Wextra -std=c99 -I../Arduino/Tracker/src synth_gen.c -o synth_gen
 *
 * Contoh pemakaian:
 *   ./synth_gen --scenario jump --format nmea --samples 60 --out ../data/input/jump.nmea
 *   ./synth_gen --scenario cross --format csv --samples 80 --out ../data/output/synth_cross.csv
 */
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>

#include "common_types.h"
#include "config.h"

typedef enum {
    SCEN_STATIONARY = 0,
    SCEN_INSIDE,
    SCEN_CROSS,
    SCEN_JUMP,
    SCEN_NOFIX,
    SCEN_CORRUPT
} ScenarioType;

typedef enum {
    OUT_FMT_NMEA = 0,
    OUT_FMT_CSV
} OutputFormat;

typedef struct {
    ScenarioType scenario;
    OutputFormat format;
    uint32_t     samples;
    uint32_t     seed;
    const char  *out_path;
    uint8_t      show_help;
    uint8_t      parse_error;
} GenConfig;

typedef struct {
    uint32_t t_sec;
    int32_t  true_lat_e6;
    int32_t  true_lon_e6;
    int32_t  raw_lat_e6;
    int32_t  raw_lon_e6;
    int32_t  filt_lat_e6;
    int32_t  filt_lon_e6;
    uint16_t speed_cmps;
    uint8_t  fix;
    uint8_t  sats;
    uint8_t  hdop_x10;
    uint8_t  corrupt_mode; /* 0=normal, 1=bad_cs, 2=trunc, 3=empty_field, 4=garbage, 5=overflow */
} SimSample;

/* ---- Helper PRNG deterministik & aritmetika integer (semua void) -- */

static void prng_next_u32(uint32_t *state, uint32_t *out) {
    *state = (*state * 1664525UL) + 1013904223UL;
    if (out != NULL) {
        *out = *state;
    }
}

static void prng_range_i32(uint32_t *state, int32_t min_v, int32_t max_v, int32_t *out) {
    uint32_t r = 0u;
    uint32_t span;

    prng_next_u32(state, &r);
    if (max_v <= min_v) {
        *out = min_v;
        return;
    }
    span = (uint32_t)(max_v - min_v + 1);
    *out = min_v + (int32_t)((r >> 8) % span);
}

/* Konversi derajat x 1e6 ke komponen NMEA ddmm.mmmm dalam integer murni */
static void e6_to_nmea_parts(int32_t deg_e6,
                             uint8_t is_lon,
                             uint16_t *deg_out,
                             uint8_t *min_int_out,
                             uint16_t *min_frac_out,
                             char *hemi_out) {
    uint32_t abs_e6;
    uint32_t deg;
    uint32_t rem_e6;
    uint32_t min_x10000;

    if (deg_e6 < 0) {
        abs_e6 = (uint32_t)(-(deg_e6 + 1)) + 1u;
        *hemi_out = is_lon ? 'W' : 'S';
    } else {
        abs_e6 = (uint32_t)deg_e6;
        *hemi_out = is_lon ? 'E' : 'N';
    }

    deg = abs_e6 / 1000000UL;
    rem_e6 = abs_e6 % 1000000UL;
    min_x10000 = (uint32_t)(((uint64_t)rem_e6 * 60ULL + 50ULL) / 100ULL);

    if (min_x10000 >= 600000UL) {
        min_x10000 -= 600000UL;
        deg++;
    }

    *deg_out      = (uint16_t)deg;
    *min_int_out  = (uint8_t)(min_x10000 / 10000UL);
    *min_frac_out = (uint16_t)(min_x10000 % 10000UL);
}

static void calc_nmea_checksum(const char *sentence_no_cs, uint8_t *cs_out) {
    uint8_t cs = 0u;
    const char *p = sentence_no_cs;

    if (p != NULL && *p == '$') {
        p++;
    }
    while (p != NULL && *p != '\0' && *p != '*') {
        cs ^= (uint8_t)(*p);
        p++;
    }
    if (cs_out != NULL) {
        *cs_out = cs;
    }
}

static void format_utc_hhmmss(uint32_t t_sec, char *buf, uint16_t cap) {
    uint32_t t = t_sec % 86400UL;
    uint32_t hh = t / 3600UL;
    uint32_t mm = (t % 3600UL) / 60UL;
    uint32_t ss = t % 60UL;

    snprintf(buf, (size_t)cap, "%02lu%02lu%02lu.00",
             (unsigned long)hh, (unsigned long)mm, (unsigned long)ss);
}

/* ---- Pembangkit Satu Sampel Simulasi ----------------------------- */

static void generate_sample(ScenarioType scen,
                            uint32_t idx,
                            uint32_t total,
                            uint32_t *rng,
                            SimSample *s) {
    int32_t noise_lat = 0;
    int32_t noise_lon = 0;

    memset(s, 0, sizeof(*s));
    s->t_sec      = (36000UL + idx) % 86400UL; /* mulai pukul 10:00:00 UTC */
    s->fix        = 1u;
    s->sats       = 8u;
    s->hdop_x10   = 12u; /* 1.2 */
    s->speed_cmps = 350u; /* ~3.5 m/s = 12.6 km/h */

    /* Noise GPS normal +-25 unit e6 (~ +-2.8 m) */
    prng_range_i32(rng, -25, 25, &noise_lat);
    prng_range_i32(rng, -25, 25, &noise_lon);

    switch (scen) {
        case SCEN_STATIONARY:
            s->true_lat_e6 = GEO_REF_LAT_E6;
            s->true_lon_e6 = GEO_REF_LON_E6;
            s->speed_cmps  = 5u;
            break;

        case SCEN_INSIDE:
            /* Bergerak bolak-balik di dalam kampus (+-40 m dari titik referensi) */
            s->true_lat_e6 = GEO_REF_LAT_E6 + (int32_t)((idx % 20u) * 15u) - 150;
            s->true_lon_e6 = GEO_REF_LON_E6 + (int32_t)(idx * 10u) - 200;
            break;

        case SCEN_CROSS: {
            /* Batas selatan poligon Kampus Ganesha (geo_polygon_data.h) berada di
             * lat_e6 = -6892950 (~161 m di selatan GEO_REF_LAT_E6 = -6891500).
             * 1/3 awal: bergerak mendekati & melintasi batas selatan;
             * 1/3 tengah: berada di luar batas selatan (~50 m) agar WARNING & EMERGENCY aktif;
             * 1/3 akhir: berbalik ke utara masuk kembali ke dalam kampus. */
            uint32_t third = (total >= 3u) ? (total / 3u) : 1u;
            int32_t start_lat = GEO_REF_LAT_E6 - 1050L; /* -6892550 (~44 m di utara batas) */
            if (idx < third) {
                s->true_lat_e6 = start_lat - (int32_t)(idx * 25u);
            } else if (idx < (third * 2u)) {
                uint32_t k = idx - third;
                s->true_lat_e6 = start_lat - (int32_t)(third * 25u) - (int32_t)(k * 20u);
            } else {
                uint32_t k = idx - (third * 2u);
                s->true_lat_e6 = start_lat - (int32_t)(third * 45u) + (int32_t)(k * 45u);
            }
            s->true_lon_e6 = GEO_REF_LON_E6 + (int32_t)(idx * 5u);
            break;
        }

        case SCEN_JUMP:
            s->true_lat_e6 = GEO_REF_LAT_E6 - (int32_t)(idx * 12u);
            s->true_lon_e6 = GEO_REF_LON_E6 + (int32_t)(idx * 12u);
            /* Sisipkan lompatan +500 m (~4500 unit e6) pada sampel ke-15 dan ke-35 */
            if (idx == 15u || idx == 35u) {
                noise_lat += 4500;
                noise_lon -= 4200;
                s->hdop_x10 = 65u; /* HDOP buruk 6.5 */
            }
            break;

        case SCEN_NOFIX:
            s->true_lat_e6 = GEO_REF_LAT_E6 - (int32_t)(idx * 15u);
            s->true_lon_e6 = GEO_REF_LON_E6 + (int32_t)(idx * 10u);
            /* No-fix singkat (4 detik: idx 10..13) & panjang (15 detik: idx 25..39) */
            if ((idx >= 10u && idx <= 13u) || (idx >= 25u && idx <= 39u)) {
                s->fix      = 0u;
                s->sats     = 2u;
                s->hdop_x10 = 99u;
            }
            break;

        case SCEN_CORRUPT:
            s->true_lat_e6 = GEO_REF_LAT_E6 - (int32_t)(idx * 10u);
            s->true_lon_e6 = GEO_REF_LON_E6 + (int32_t)(idx * 10u);
            if (idx % 6u == 1u) {
                s->corrupt_mode = 1u; /* checksum salah */
            } else if (idx % 6u == 2u) {
                s->corrupt_mode = 2u; /* kalimat terpotong */
            } else if (idx % 6u == 3u) {
                s->corrupt_mode = 3u; /* field kosong */
            } else if (idx % 6u == 4u) {
                s->corrupt_mode = 4u; /* karakter acak */
            } else if (idx % 12u == 5u) {
                s->corrupt_mode = 5u; /* buffer overflow (> NMEA_BUF_LEN) */
            }
            break;
    }

    s->raw_lat_e6  = s->true_lat_e6 + noise_lat;
    s->raw_lon_e6  = s->true_lon_e6 + noise_lon;
    /* Untuk mode CSV, filt mendekati posisi sebenarnya (tanpa lonjakan ekstrem) */
    s->filt_lat_e6 = s->true_lat_e6 + (noise_lat / 4);
    s->filt_lon_e6 = s->true_lon_e6 + (noise_lon / 4);
}

/* ---- Penulis Output NMEA & CSV ------------------------------------ */

static void write_nmea_epoch(FILE *fp, const SimSample *s) {
    char utc[16];
    char body_gga[128];
    char body_rmc[128];
    uint16_t lat_deg = 0u, lat_frac = 0u;
    uint16_t lon_deg = 0u, lon_frac = 0u;
    uint8_t lat_min = 0u, lon_min = 0u;
    char lat_hemi = 'S', lon_hemi = 'E';
    uint8_t cs_gga = 0u, cs_rmc = 0u;
    uint32_t knots_x10;

    if (s->corrupt_mode == 4u) {
        fprintf(fp, "###GARBAGE_NOISE_$$$***\r\n");
        return;
    }
    if (s->corrupt_mode == 5u) {
        fprintf(fp, "$GPGGA,100005.00,0653.4900,S,10736.6420,E,1,08,1.2,768.0,M,0.0,M,,"
                    "EXTRA_PADDING_TO_EXCEED_96_BYTE_BUFFER_LIMIT_1234567890*00\r\n");
        return;
    }

    format_utc_hhmmss(s->t_sec, utc, (uint16_t)sizeof(utc));
    e6_to_nmea_parts(s->raw_lat_e6, 0u, &lat_deg, &lat_min, &lat_frac, &lat_hemi);
    e6_to_nmea_parts(s->raw_lon_e6, 1u, &lon_deg, &lon_min, &lon_frac, &lon_hemi);

    if (s->fix == 0u) {
        snprintf(body_gga, sizeof(body_gga),
                 "$GPGGA,%s,,,,,0,%02u,%.1f,768.0,M,0.0,M,,",
                 utc, (unsigned)s->sats, (double)s->hdop_x10 / 10.0);
        snprintf(body_rmc, sizeof(body_rmc),
                 "$GPRMC,%s,V,,,,,,,141226,,,N",
                 utc);
    } else if (s->corrupt_mode == 3u) {
        /* Field koordinat/HDOP kosong */
        snprintf(body_gga, sizeof(body_gga),
                 "$GPGGA,%s,,%c,%03u%02u.%04u,%c,1,%02u,,768.0,M,0.0,M,,",
                 utc, lat_hemi,
                 (unsigned)lon_deg, (unsigned)lon_min, (unsigned)lon_frac, lon_hemi,
                 (unsigned)s->sats);
        snprintf(body_rmc, sizeof(body_rmc),
                 "$GPRMC,%s,A,,,,0.0,180.0,141226,,,A",
                 utc);
    } else {
        knots_x10 = ((uint32_t)s->speed_cmps * 100UL) / 514UL;
        snprintf(body_gga, sizeof(body_gga),
                 "$GPGGA,%s,%02u%02u.%04u,%c,%03u%02u.%04u,%c,%u,%02u,%.1f,768.0,M,0.0,M,,",
                 utc,
                 (unsigned)lat_deg, (unsigned)lat_min, (unsigned)lat_frac, lat_hemi,
                 (unsigned)lon_deg, (unsigned)lon_min, (unsigned)lon_frac, lon_hemi,
                 (unsigned)s->fix, (unsigned)s->sats, (double)s->hdop_x10 / 10.0);
        snprintf(body_rmc, sizeof(body_rmc),
                 "$GPRMC,%s,A,%02u%02u.%04u,%c,%03u%02u.%04u,%c,%lu.%lu,180.0,141226,,,A",
                 utc,
                 (unsigned)lat_deg, (unsigned)lat_min, (unsigned)lat_frac, lat_hemi,
                 (unsigned)lon_deg, (unsigned)lon_min, (unsigned)lon_frac, lon_hemi,
                 (unsigned long)(knots_x10 / 10UL), (unsigned long)(knots_x10 % 10UL));
    }

    calc_nmea_checksum(body_gga, &cs_gga);
    calc_nmea_checksum(body_rmc, &cs_rmc);

    if (s->corrupt_mode == 1u) {
        cs_gga ^= 0xFFu; /* Rusak checksum */
    }
    if (s->corrupt_mode == 2u) {
        /* Potong kalimat sebelum '*' */
        fprintf(fp, "%.24s\r\n", body_gga);
        fprintf(fp, "%s*%02X\r\n", body_rmc, (unsigned)cs_rmc);
        return;
    }

    fprintf(fp, "%s*%02X\r\n", body_gga, (unsigned)cs_gga);
    fprintf(fp, "%s*%02X\r\n", body_rmc, (unsigned)cs_rmc);
}

static void write_csv_epoch(FILE *fp, const SimSample *s, uint8_t *outside_cnt, uint8_t *emerg_latch) {
    /* Selaras dengan batas selatan Kampus Ganesha (lat_e6 = -6892950) */
    int32_t delta_lat_e6 = s->filt_lat_e6 - (-6892950L);
    int32_t dist_m = (delta_lat_e6 * (int32_t)GEO_MM_PER_E6_LAT) / 1000;
    uint8_t state = (uint8_t)TS_TRACKING_INSIDE;
    uint8_t warning = 0u;

    if (s->corrupt_mode == 2u) {
        fprintf(fp, "%lu,-6891500,107610700,CORRUPT_LINE\r\n", (unsigned long)s->t_sec);
        return;
    }

    if (s->fix == 0u) {
        state = (uint8_t)TS_NO_FIX;
        dist_m = 0;
    } else if (dist_m >= (int32_t)GEO_MARGIN_M) {
        *outside_cnt = 0u;
        state = (uint8_t)TS_TRACKING_INSIDE;
    } else if (dist_m >= 0) {
        *outside_cnt = 0u;
        state = (uint8_t)TS_NEAR_BOUNDARY;
    } else {
        if (*outside_cnt < 255u) {
            (*outside_cnt)++;
        }
        if (*outside_cnt < (uint8_t)N_OUTSIDE_CONFIRM) {
            state = (uint8_t)TS_OUTSIDE_PENDING;
        } else {
            state = (uint8_t)TS_OUTSIDE_CONFIRMED;
            warning = 1u;
            if (*outside_cnt >= (uint8_t)(N_OUTSIDE_CONFIRM + EMERGENCY_DELAY_S)) {
                *emerg_latch = 1u;
            }
        }
    }

    /* Urutan sesuai LOG_CSV_HEADER:
     * t,lat_raw,lon_raw,lat_filt,lon_filt,fix,sats,hdop,state,dist_edge,warning,emergency */
    fprintf(fp, "%lu,%ld,%ld,%ld,%ld,%u,%u,%u,%u,%d,%u,%u\r\n",
            (unsigned long)s->t_sec,
            (long)s->raw_lat_e6, (long)s->raw_lon_e6,
            (long)s->filt_lat_e6, (long)s->filt_lon_e6,
            (unsigned)s->fix, (unsigned)s->sats, (unsigned)s->hdop_x10,
            (unsigned)state, (int)dist_m,
            (unsigned)warning, (unsigned)(*emerg_latch));
}

/* ---- Parsing Argumen CLI ------------------------------------------ */

static void parse_args(int argc, char **argv, GenConfig *cfg) {
    int i;

    cfg->scenario    = SCEN_CROSS;
    cfg->format      = OUT_FMT_NMEA;
    cfg->samples     = 60u;
    cfg->seed        = 2026u;
    cfg->out_path    = NULL;
    cfg->show_help   = 0u;
    cfg->parse_error = 0u;

    for (i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--help") == 0 || strcmp(argv[i], "-h") == 0) {
            cfg->show_help = 1u;
            return;
        } else if (strcmp(argv[i], "--scenario") == 0 && (i + 1) < argc) {
            i++;
            if (strcmp(argv[i], "stationary") == 0)      { cfg->scenario = SCEN_STATIONARY; }
            else if (strcmp(argv[i], "inside") == 0)     { cfg->scenario = SCEN_INSIDE; }
            else if (strcmp(argv[i], "cross") == 0)      { cfg->scenario = SCEN_CROSS; }
            else if (strcmp(argv[i], "jump") == 0)       { cfg->scenario = SCEN_JUMP; }
            else if (strcmp(argv[i], "nofix") == 0)      { cfg->scenario = SCEN_NOFIX; }
            else if (strcmp(argv[i], "corrupt") == 0)    { cfg->scenario = SCEN_CORRUPT; }
            else {
                fprintf(stderr, "Skenario tidak dikenal: %s\n", argv[i]);
                cfg->parse_error = 1u;
                return;
            }
        } else if (strcmp(argv[i], "--format") == 0 && (i + 1) < argc) {
            i++;
            if (strcmp(argv[i], "nmea") == 0)     { cfg->format = OUT_FMT_NMEA; }
            else if (strcmp(argv[i], "csv") == 0) { cfg->format = OUT_FMT_CSV; }
            else {
                fprintf(stderr, "Format tidak dikenal: %s (pilih nmea atau csv)\n", argv[i]);
                cfg->parse_error = 1u;
                return;
            }
        } else if (strcmp(argv[i], "--samples") == 0 && (i + 1) < argc) {
            i++;
            cfg->samples = (uint32_t)strtoul(argv[i], NULL, 10);
            if (cfg->samples == 0u) {
                cfg->samples = 1u;
            }
        } else if (strcmp(argv[i], "--seed") == 0 && (i + 1) < argc) {
            i++;
            cfg->seed = (uint32_t)strtoul(argv[i], NULL, 10);
        } else if (strcmp(argv[i], "--out") == 0 && (i + 1) < argc) {
            i++;
            cfg->out_path = argv[i];
        } else {
            fprintf(stderr, "Argumen tidak valid: %s\n", argv[i]);
            cfg->parse_error = 1u;
            return;
        }
    }
}

static void print_usage(const char *prog) {
    printf("Pemakaian: %s [opsi]\n"
           "  --scenario <stationary|inside|cross|jump|nofix|corrupt> (default: cross)\n"
           "  --format   <nmea|csv>                                   (default: nmea)\n"
           "  --samples  <jumlah_detik>                               (default: 60)\n"
           "  --seed     <angka_seed>                                 (default: 2026)\n"
           "  --out      <file_output>                                (default: stdout)\n",
           prog);
}

int main(int argc, char **argv) {
    GenConfig cfg;
    FILE *fp = stdout;
    uint32_t rng;
    uint32_t i;
    uint8_t outside_cnt = 0u;
    uint8_t emerg_latch = 0u;

    parse_args(argc, argv, &cfg);
    if (cfg.parse_error != 0u) {
        print_usage(argv[0]);
        return 1;
    }
    if (cfg.show_help != 0u) {
        print_usage(argv[0]);
        return 0;
    }

    if (cfg.out_path != NULL) {
        fp = fopen(cfg.out_path, "wb");
        if (fp == NULL) {
            perror("Gagal membuka file output");
            return 1;
        }
    }

    rng = cfg.seed;

    if (cfg.format == OUT_FMT_CSV) {
        fprintf(fp, "%s\r\n", LOG_CSV_HEADER);
    }

    for (i = 0u; i < cfg.samples; i++) {
        SimSample s;
        generate_sample(cfg.scenario, i, cfg.samples, &rng, &s);

        if (cfg.format == OUT_FMT_NMEA) {
            write_nmea_epoch(fp, &s);
        } else {
            write_csv_epoch(fp, &s, &outside_cnt, &emerg_latch);
        }
    }

    if (fp != stdout) {
        fclose(fp);
        fprintf(stderr, "Berhasil menulis %lu sampel ke %s\n",
                (unsigned long)cfg.samples, cfg.out_path);
    }

    return 0;
}