// tipe data dan struct bersama antar modul (A, B, C, D)
// koordinat pakai int32_t skala 1e6 (1 unit ~ 0.11 m), selatan/barat negatif
#ifndef COMMON_TYPES_H
#define COMMON_TYPES_H

#include <stdint.h>
#include "config.h"

#ifdef __cplusplus
extern "C" {
#endif

// flag status pada GpsFix.flags
#define GPSF_VALID          0x01u
#define GPSF_CHECKSUM_OK    0x02u
#define GPSF_FIELD_MISSING  0x04u
#define GPSF_HAVE_GGA       0x08u
#define GPSF_HAVE_RMC       0x10u
#define GPSF_RMC_ACTIVE     0x20u
#define GPSF_QUALITY_BAD    0x40u

// data 1 epoch GPS hasil gabungan GGA + RMC
typedef struct {
    int32_t  lat_e6;      // derajat x 1e6
    int32_t  lon_e6;
    uint32_t t_sec;       // detik sejak 00:00 UTC (0..86399)
    uint16_t speed_cmps;  // cm/s
    uint8_t  fix;         // 0 = no fix, 1 = GPS, 2 = DGPS
    uint8_t  sats;
    uint8_t  hdop_x10;    // HDOP x 10 (maks 255)
    uint8_t  flags;       // bit GPSF_*
} GpsFix;

typedef enum {
    PARSE_OK_GGA = 0,
    PARSE_OK_RMC,
    PARSE_IGNORED,
    PARSE_EMPTY,
    PARSE_ERR_FORMAT,
    PARSE_ERR_CHECKSUM,
    PARSE_ERR_FIELD,
    PARSE_ERR_RANGE,
    PARSE_ERR_OVERFLOW
} ParseStatus;

// output filter (cek valid dan no_fix sebelum pakai lat/lon)
typedef struct {
    int32_t  lat_e6, lon_e6;
    uint32_t t_sec;
    uint8_t  valid;
    uint8_t  accepted;
    uint8_t  held;
    uint8_t  no_fix;
} FilteredPos;

// state internal filter (~72 byte SRAM)
typedef struct {
    int32_t  last_lat_e6, last_lon_e6;
    uint32_t last_t_sec;
    uint8_t  have_last;
    uint8_t  reject_count;
    uint8_t  nofix_s;
    int32_t  med_lat[MEDIAN_WINDOW];
    int32_t  med_lon[MEDIAN_WINDOW];
    uint8_t  med_n, med_idx;
    int32_t  ema_lat_e6, ema_lon_e6;
    uint8_t  ema_init;
} FilterState;

// state machine geofence (urutannya dipakai di log CSV)
typedef enum {
    TS_INIT = 0,
    TS_NO_FIX,
    TS_TRACKING_INSIDE,
    TS_NEAR_BOUNDARY,
    TS_OUTSIDE_PENDING,
    TS_OUTSIDE_CONFIRMED
} TrackerState;

// output geofence (dist_edge_m: positif di dalam, negatif di luar)
typedef struct {
    uint8_t  inside;
    uint8_t  near_boundary;
    uint8_t  warning;
    uint8_t  emergency;
    int16_t  dist_edge_m;
    TrackerState state;
} GeoResult;

// state internal geofence
typedef struct {
    TrackerState state;
    uint8_t  outside_count;
    uint8_t  inside_count;
    uint16_t outside_s;
    uint8_t  emergency_latched;
} GeoState;

// 1 baris log CSV (kolom sesuai LOG_CSV_HEADER)
typedef struct {
    uint32_t t_sec;
    int32_t  lat_raw_e6, lon_raw_e6;
    int32_t  lat_filt_e6, lon_filt_e6;
    int16_t  dist_edge_m;
    uint8_t  fix, sats, hdop_x10;
    uint8_t  state;
    uint8_t  warning, emergency;
} LogRecord;

#ifdef __cplusplus
}
#endif

#endif
