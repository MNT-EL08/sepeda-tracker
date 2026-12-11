/*
 * common_types.h - KONTRAK ANTARMUKA antar modul (A, B, C, D).
 *
 * Aturan perubahan:
 *  - Menambah field di bagian milik sendiri (FilterState = B, GeoState = C,
 *    LogRecord = D): boleh, beri tahu tim.
 *  - Mengubah field/arti struct yang dipakai bersama (GpsFix, FilteredPos,
 *    GeoResult): WAJIB disepakati semua anggota.
 *
 * Konvensi:
 *  - Koordinat: derajat x 1e6, int32_t (1 unit ~ 0.11 m). Lintang selatan
 *    dan bujur barat NEGATIF.
 *  - Semua fungsi bertipe void; hasil lewat pointer ke struct (output param).
 *  - Tanpa malloc, tanpa float di jalur Arduino.
 */
#ifndef COMMON_TYPES_H
#define COMMON_TYPES_H

#include <stdint.h>
#include "config.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ================================================================== */
/* A: GPS Acquisition & Validasi                                       */
/* ================================================================== */

/* Bit pada GpsFix.flags.
 * Parser (nmea_parser) mengisi bit CHECKSUM/FIELD/HAVE/ACTIVE.
 * Validator (gps_validate) mengisi QUALITY_BAD dan VALID. */
#define GPSF_VALID          0x01u /* lolos SEMUA cek: checksum, rentang, fix, sats, HDOP */
#define GPSF_CHECKSUM_OK    0x02u /* checksum XOR cocok */
#define GPSF_FIELD_MISSING  0x04u /* ada field penting yang kosong */
#define GPSF_HAVE_GGA       0x08u /* data GGA (posisi, sats, HDOP) sudah masuk */
#define GPSF_HAVE_RMC       0x10u /* data RMC (status, kecepatan) sudah masuk */
#define GPSF_RMC_ACTIVE     0x20u /* RMC status 'A' (valid); 'V' = void */
#define GPSF_QUALITY_BAD    0x40u /* sats < MIN_SATS atau HDOP > HDOP_MAX */

/* Satu "epoch" (1 detik) hasil gabungan GGA + RMC dengan t_sec sama.
 * GGA: posisi, fix, sats, HDOP. RMC: status A/V, kecepatan. */
typedef struct {
    int32_t  lat_e6;      /* derajat x 1e6 */
    int32_t  lon_e6;
    uint32_t t_sec;       /* detik sejak 00:00 UTC (0..86399) */
    uint16_t speed_cmps;  /* cm/s (dari RMC knot: 1 knot = 51.44 cm/s) */
    uint8_t  fix;         /* 0 = no fix, 1 = GPS, 2 = DGPS (field GGA) */
    uint8_t  sats;
    uint8_t  hdop_x10;    /* HDOP x 10, dijenuhkan di 255 */
    uint8_t  flags;       /* bit GPSF_* */
} GpsFix;

/* Hasil gps_parse_line(). Tipe kalimat ikut dilaporkan agar assembler
 * dapat menggabungkan GGA + RMC menjadi satu GpsFix. */
typedef enum {
    PARSE_OK_GGA = 0,     /* GGA terparsing & checksum OK */
    PARSE_OK_RMC,         /* RMC terparsing & checksum OK */
    PARSE_IGNORED,        /* kalimat sah tapi bukan GGA/RMC (GSV, GSA, ...) */
    PARSE_EMPTY,          /* baris kosong */
    PARSE_ERR_FORMAT,     /* tidak diawali '$', tidak ada '*', terpotong */
    PARSE_ERR_CHECKSUM,   /* checksum XOR tidak cocok */
    PARSE_ERR_FIELD,      /* jumlah field kurang / field penting kosong */
    PARSE_ERR_RANGE,      /* nilai di luar rentang (lat/lon/jam/menit) */
    PARSE_ERR_OVERFLOW    /* kalimat melebihi NMEA_BUF_LEN, dibuang */
} ParseStatus;

/* ================================================================== */
/* B: Filter & Penolakan Lompatan                                      */
/* ================================================================== */

/* Keluaran filter. Konsumen (C) WAJIB membaca 'valid' dan 'no_fix'
 * sebelum memakai lat/lon. */
typedef struct {
    int32_t  lat_e6, lon_e6;   /* posisi terfilter (ditahan saat held) */
    uint32_t t_sec;
    uint8_t  valid;       /* 1 jika lat/lon bisa dipakai (sudah ada posisi) */
    uint8_t  accepted;    /* 1 jika sampel ini lolos gating */
    uint8_t  held;        /* 1 jika memakai posisi sebelumnya (hold) */
    uint8_t  no_fix;      /* 1 jika fix hilang > NOFIX_TIMEOUT_S */
} FilteredPos;

/* State internal filter (milik B, boleh ditambah). Perkiraan ukuran
 * dengan MEDIAN_WINDOW=5: ~80 byte SRAM. */
typedef struct {
    int32_t  last_lat_e6, last_lon_e6;  /* posisi mentah terakhir yang DITERIMA */
    uint32_t last_t_sec;
    uint8_t  have_last;                 /* sudah ada sampel yang diterima */
    uint8_t  reject_count;              /* penolakan beruntun (untuk re-anchor) */
    uint8_t  nofix_s;                   /* detik berturut-turut tanpa fix */
    int32_t  med_lat[MEDIAN_WINDOW];
    int32_t  med_lon[MEDIAN_WINDOW];
    uint8_t  med_n, med_idx;
    int32_t  ema_lat_e6, ema_lon_e6;
    uint8_t  ema_init;
} FilterState;

/* ================================================================== */
/* C: Geofence & Alert / Emergency                                     */
/* ================================================================== */

/* State machine utama. Urutan nilai tidak boleh diubah (dipakai di log). */
typedef enum {
    TS_INIT = 0,
    TS_NO_FIX,
    TS_TRACKING_INSIDE,
    TS_NEAR_BOUNDARY,
    TS_OUTSIDE_PENDING,    /* di luar, menunggu N konfirmasi */
    TS_OUTSIDE_CONFIRMED   /* terkonfirmasi di luar -> WARNING (+ EMERGENCY setelah delay) */
} TrackerState;

/* Keluaran geofence. dist_edge_m: POSITIF di dalam polygon (jarak ke tepi
 * terdekat), NEGATIF di luar, dijenuhkan pada +-32767. */
typedef struct {
    uint8_t  inside;
    uint8_t  near_boundary;
    uint8_t  warning;
    uint8_t  emergency;
    int16_t  dist_edge_m;
    TrackerState state;
} GeoResult;

/* State internal geofence (milik C, boleh ditambah). */
typedef struct {
    TrackerState state;
    uint8_t  outside_count;     /* sampel beruntun di luar */
    uint8_t  inside_count;      /* sampel beruntun di dalam */
    uint16_t outside_s;         /* detik sejak OUTSIDE_CONFIRMED (untuk eskalasi) */
    uint8_t  emergency_latched; /* tetap 1 sampai kembali di dalam N_INSIDE_CONFIRM */
} GeoState;

/* ================================================================== */
/* D: Logging & Protokol                                               */
/* ================================================================== */

/* Satu baris log = satu record. Urutan kolom CSV: lihat LOG_CSV_HEADER. */
typedef struct {
    uint32_t t_sec;
    int32_t  lat_raw_e6, lon_raw_e6;
    int32_t  lat_filt_e6, lon_filt_e6;
    int16_t  dist_edge_m;
    uint8_t  fix, sats, hdop_x10;
    uint8_t  state;             /* TrackerState */
    uint8_t  warning, emergency;
} LogRecord;

#ifdef __cplusplus
}
#endif

#endif /* COMMON_TYPES_H */