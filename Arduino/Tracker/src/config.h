// parameter sistem dan justifikasi singkat (dipakai di build Arduino & PC)
#ifndef CONFIG_H
#define CONFIG_H

// akuisisi GPS (Modul A)
#define GPS_BAUD                9600UL      // baud default modul GY-GPSV3-NEO
#define GPS_UPDATE_HZ           1           // 1 Hz cukup utk sepeda kampus, hemat CPU & RAM
#define NMEA_BUF_LEN            96          // maks kalimat NMEA 82 char + margin + '\0'
#define MIN_SATS                4           // min 4 satelit utk fix 3D
#define HDOP_MAX_X10            50          // HDOP > 5.0 error posisi terlalu besar
#define LAT_MAX_E6              90000000L   // batas lintang valid (+-90 deg)
#define LON_MAX_E6              180000000L  // batas bujur valid (+-180 deg)

// filter & outlier gating (Modul B)
#define GATE_MAX_SPEED_CMPS     1000        // 10 m/s (36 km/jam), di atas ini dianggap lompatan
#define GATE_SLACK_CM           500         // margin 5 m utk derau GPS normal saat dt kecil
#define REANCHOR_REJECTS        5           // re-anchor setelah 5 reject beruntun biar tidak nyangkut
#define MEDIAN_WINDOW           5           // median 5 sampel tolak 1-2 spike, hemat RAM (40 B)
#define EMA_ALPHA_Q8            77          // 77/256 ~ 0.30, kompromi derau stasioner vs lag gerak
#define NOFIX_TIMEOUT_S         10          // hold posisi maks 10 s saat sinyal hilang sebentar

// geofence & alert (Modul C)
#define N_OUTSIDE_CONFIRM       5           // 5 sampel beruntun di luar -> tekan false warning
#define N_INSIDE_CONFIRM        3           // 3 sampel di dalam -> hysteresis biar LED gak kedip
#define GEO_MARGIN_M            8           // zona dekat batas 8 m (sesuai CEP95)
#define EMERGENCY_DELAY_S       10          // jeda 10 s setelah warning sebelum emergency aktif
#define POLY_MAX_POINTS         16          // maks titik poligon di PROGMEM

// titik referensi lokal Kampus Ganesha ITB (skala 1e6)
#define GEO_REF_LAT_E6          (-6891500L)
#define GEO_REF_LON_E6          (107610700L)

// konversi 1e-6 deg ke mm di lintang Bandung (~ -6.9 deg)
#define GEO_MM_PER_E6_LAT       111
#define GEO_MM_PER_E6_LON       110

// pin Arduino Uno & logging (Modul C & D)
#define PIN_GPS_RX              4           // ke TX modul GPS (SoftwareSerial)
#define PIN_GPS_TX              3           // ke RX modul GPS
#define PIN_EMERGENCY           7           // LED merah emergency (HIGH = nyala)
#define PIN_WARNING             8           // LED kuning warning (HIGH = nyala)

#define PC_BAUD                 115200UL    // 115200 biar kirim 1 baris CSV (~90 B) cepat (~8 ms)
#define LOG_MODE_SERIAL         1           // serial streaming lebih hemat SRAM drpd SD card
#define LOG_LINE_MAX            96
#define LOG_RING_SLOTS          4
#define LOG_FORMAT_VERSION      1

#define LOG_CSV_HEADER \
    "t,lat_raw,lon_raw,lat_filt,lon_filt,fix,sats,hdop,state,dist_edge,warning,emergency"

#define MEM_FREE_MIN_BYTES      300         // ambang peringatan low-RAM Arduino Uno

#endif
