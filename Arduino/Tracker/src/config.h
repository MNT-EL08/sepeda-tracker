/*
 * config.h - SEMUA parameter sistem + justifikasi (syarat tugas).
 *
 * Aturan:
 *  - Nilai di sini adalah NILAI AWAL USULAN. Setelah uji, perbarui nilai
 *    dan komentar "Justifikasi" dengan hasil pengujian (angka/grafik).
 *  - Tidak ada "magic number" di file .c lain; semuanya merujuk ke sini.
 *  - Dipakai bersama oleh build Arduino dan build PC (tanpa #include Arduino).
 */
#ifndef CONFIG_H
#define CONFIG_H

/* ------------------------------------------------------------------ */
/* 1. Akuisisi GPS (Pemilik: A)                                        */
/* ------------------------------------------------------------------ */

/* Baud GPS. Justifikasi: default umum modul NEO-6M. */
#define GPS_BAUD                9600UL

/* Update rate. Justifikasi: 1 Hz cukup untuk jalan kaki/sepeda kampus
 * (<= 10 m/s); hemat CPU, RAM, dan bandwidth UART 9600. */
#define GPS_UPDATE_HZ           1

/* Buffer satu kalimat NMEA. Justifikasi: maks. kalimat NMEA = 82 karakter
 * (termasuk $ dan CR LF) + margin + '\0'. Lebih kecil = risiko terpotong,
 * lebih besar = buang SRAM (Uno hanya 2 KB). */
#define NMEA_BUF_LEN            96

/* Satelit minimum. Justifikasi: >= 4 satelit untuk solusi 3D yang layak. */
#define MIN_SATS                4

/* HDOP maksimum, dalam persepuluhan (50 = 5.0). Justifikasi: di atas 5
 * error posisi terlalu besar. VERIFIKASI dari uji stasioner. */
#define HDOP_MAX_X10            50

/* Rentang koordinat valid (derajat x 1e6). Seluruh bumi; cek rentang
 * kasar menangkap field rusak. */
#define LAT_MAX_E6              90000000L
#define LON_MAX_E6              180000000L

/* ------------------------------------------------------------------ */
/* 2. Filter & penolakan lompatan (Pemilik: B)                         */
/* ------------------------------------------------------------------ */

/* Kecepatan maks. untuk speed gating, cm/s (1000 = 10 m/s = 36 km/h).
 * Justifikasi: di atas kecepatan wajar sepeda kampus; lebih tinggi dari
 * ini dianggap lompatan (bukan gerak nyata). */
#define GATE_MAX_SPEED_CMPS     1000

/* Kelonggaran jarak gating (cm) di atas v_maks * dt.
 * Justifikasi: derau GPS sekitar 2-5 m (CEP); tanpa slack, sampel valid
 * diam-diam ditolak saat dt kecil. */
#define GATE_SLACK_CM           500

/* Re-anchor setelah sekian penolakan beruntun. Justifikasi: mencegah
 * filter "terkunci" pada posisi lama setelah gerak yang sah. Risiko:
 * lompatan palsu yang berlangsung >= 5 s akan diterima. */
#define REANCHOR_REJECTS        5

/* Jendela median (ganjil, maks. 5). Justifikasi: median menolak spike
 * tunggal tanpa terbawa nilainya (lebih tahan outlier daripada rata-rata).
 * Ukuran array FilterState bergantung pada nilai ini. */
#define MEDIAN_WINDOW           5

/* EMA alpha dalam Q8 (77/256 = 0.30). Justifikasi: trade-off derau vs lag;
 * KEPUTUSAN FINAL dari uji stasioner + jalan (coba 0.2-0.5).
 * Rumus: y += ((x - y) * ALPHA_Q8) >> 8  (pada selisih, bukan absolut,
 * agar tidak overflow int32). */
#define EMA_ALPHA_Q8            77

/* Timeout no-fix (detik). Di bawah ini: tahan (hold) posisi terakhir;
 * di atas: status NO_FIX. Justifikasi: kehilangan fix singkat (pohon,
 * gedung) lazim; terlalu lama menahan = posisi basi menyesatkan. */
#define NOFIX_TIMEOUT_S        10

/* ------------------------------------------------------------------ */
/* 3. Geofence & alert (Pemilik: C)                                    */
/* ------------------------------------------------------------------ */

/* Konfirmasi "di luar" (N sampel beruntun = N detik pada 1 Hz).
 * Justifikasi: menekan false warning akibat derau dekat gedung;
 * latensi deteksi maks. ~N detik (belum termasuk lag filter). */
#define N_OUTSIDE_CONFIRM       5

/* Konfirmasi kembali "di dalam". Justifikasi: hysteresis, warning tidak
 * berkedip di tepi. */
#define N_INSIDE_CONFIRM        3

/* Zona penyangga dari tepi polygon (meter). Justifikasi: disesuaikan
 * dengan CEP95 hasil uji stasioner (5-10 m). */
#define GEO_MARGIN_M            8

/* Eskalasi warning -> emergency: detik berada di status OUTSIDE_CONFIRMED
 * sebelum emergency aktif. USULAN BARU (workflow awal menyalakan keduanya
 * bersamaan). Setel 0 untuk perilaku lama. Emergency TIDAK PERNAH dipicu
 * oleh no-fix saja. */
#define EMERGENCY_DELAY_S       10

/* Polygon: jumlah titik maks. (disimpan di PROGMEM). Justifikasi:
 * 8-16 titik cukup mewakili batas kampus tanpa memakan SRAM. */
#define POLY_MAX_POINTS         16

/* Titik referensi lokal (sekitar Kampus Ganesha ITB) - derajat x 1e6.
 * PERKIRAAN KASAR, C wajib memverifikasi dengan peta + survei lapangan.
 * Polygon & posisi dikonversi ke meter relatif titik ini supaya
 * perhitungan integer tidak overflow. */
#define GEO_REF_LAT_E6          (-6891500L)
#define GEO_REF_LON_E6          (107610700L)

/* Konversi derajat -> milimeter di sekitar Bandung (lat ~ -6.9 deg):
 *   1e-6 deg lintang = 111.2 mm  -> 111
 *   1e-6 deg bujur   = 111.2 * cos(6.9 deg) = 110.4 mm -> 110
 * Galat pembulatan <= 0.4 %, jauh di bawah derau GPS (~3 m). Hanya
 * berlaku untuk area kecil dekat GEO_REF (bukan global). */
#define GEO_MM_PER_E6_LAT       111
#define GEO_MM_PER_E6_LON       110

/* ------------------------------------------------------------------ */
/* 4. Output: pin, log, protokol (Pemilik: C untuk pin, D untuk log)   */
/* ------------------------------------------------------------------ */

/* Pin (hanya dipakai hal_arduino.cpp). SESUAIKAN dengan board & wiring. */
#define PIN_GPS_RX              4   /* ke TX modul GPS (SoftwareSerial pada Uno) */
#define PIN_GPS_TX              3   /* ke RX modul GPS */
#define PIN_EMERGENCY           7   /* output digital: HIGH = emergency */
#define PIN_WARNING             8   /* LED/buzzer warning */

/* Baud ke PC. Justifikasi: 115200 membuat Serial.print tidak memblokir lama
 * (baris ~90 B = ~8 ms) sehingga byte GPS tidak hilang. */
#define PC_BAUD                 115200UL

/* Mode log: 1 = streaming serial, 0 = SD. Justifikasi: pustaka SD di Uno
 * memakai >= ~700 B SRAM dari 2048 B; streaming serial jauh lebih hemat. */
#define LOG_MODE_SERIAL         1

#define LOG_LINE_MAX            96   /* panjang maks. satu baris CSV */
#define LOG_RING_SLOTS          4    /* ring buffer record (kecil, hemat RAM) */
#define LOG_FORMAT_VERSION      1

/* Header CSV (urutan kolom = urutan di LogRecord). */
#define LOG_CSV_HEADER \
    "t,lat_raw,lon_raw,lat_filt,lon_filt,fix,sats,hdop,state,dist_edge,warning,emergency"

/* Ambang peringatan memori. Jika free RAM < ini, tracker mengirim peringatan
 * di log (bukan crash diam-diam). */
#define MEM_FREE_MIN_BYTES      300

#endif /* CONFIG_H */