# Catatan Kontribusi Anggota — Kelompok 2

Dokumen ini merangkum pembagian subsistem, berkas yang dikerjakan, serta riwayat kontribusi pada repositori `sepeda-tracker` untuk Tugas Besar EL2008 Pemecahan Masalah dengan Pemrograman.

| Peran | Nama | NIM | Akun Git / Commit | Subsistem & Berkas Utama |
|---|---|---|---|---|
| **Anggota A** | Arthur Cornelius Bangun | 13224055 | `thur055` | Akuisisi & validasi GPS: `gps_uart.c/.h`, `nmea_parser.c/.h`, `gps_validate.c/.h`, wrapper `Tracker.ino` |
| **Anggota B** | Hamzah Abdul Rahim | 13224066 | `Hamzah Abdul Rahim` (`hamdulr`) | Filter & penolakan lompatan: `filter.c/.h`, `outlier_gate.c/.h`, `geo_math.c/.h`, `tests/test_filter.c`, integrasi PR & kalibrasi lapangan, `pc/live_viewer.html` |
| **Anggota C** | Rafif Hilman Muhammad | 13224073 | `Rafif Hilman Muhammad` | Geofence & alert/emergency: `geofence.c/.h`, `geo_polygon_data.h`, `alert.c/.h`, `emergency_if.c/.h` |
| **Anggota D** | Salman Santika Abdullah | 13224084 | `MNT-EL08` | Kontrak HAL/protokol/logger/PC: `common_types.h`, `config.h`, `hal.h`, `hal_arduino.cpp`, `logger.c/.h`, `protocol.c/.h`, `memory_monitor.c/.h`, `main_tracker.c/.h`, `pc/*`, `data/*`, `tests/test_protocol_logger.c`, `tools/dashboard.html`, `docs/arsitektur_dfd.md`, `README.md` |

## Ringkasan Aktivitas Per Anggota

- **Anggota A (Arthur Cornelius Bangun — 13224055):** Mengimplementasikan pembacaan ring-buffer UART non-blocking, parser NMEA `$GPGGA`/`$GPRMC` tanpa `malloc`, verifikasi checksum XOR, serta validasi status fix/satelit/HDOP.
- **Anggota B (Hamzah Abdul Rahim — 13224066):** Mengimplementasikan perhitungan jarak & selisih waktu integer (`geo_math`), quality & speed gating dengan re-anchor (`outlier_gate`), filter median-5 + EMA Q8 (`filter`), unit test `tests/test_filter.c` (34 kasus), integrasi akhir & perbaikan kompatibilitas AVR, uji lapangan hardware Arduino Uno + GY-GPSV3-NEO (`real_stationary.csv`, `real_near_boundary.csv`, `real_cross.csv`), serta viewer peta langsung `pc/live_viewer.html`.
- **Anggota C (Rafif Hilman Muhammad — 13224073):** Menyusun 12 titik poligon Kampus Ganesha (`geo_polygon_data.h`), mengimplementasikan *ray casting* + jarak tepi integer (`geofence`), hysteresis konfirmasi keluar/masuk, serta modul `alert` & `emergency_if`.
- **Anggota D (Salman Santika Abdullah — 13224084):** Menyusun kontrak bersama & `config.h`, implementasi HAL Arduino/PC, logger ring-buffer, serialisasi/parser CSV toleran baris rusak, pemantau SRAM runtime, program simulasi & analisis PC (`synth_gen`, `sim_tracker`, `analyze_log`), grafik SVG, *replay dashboard* HTML offline (`tools/dashboard.html`), DFD/flowchart, serta unit test modul D (`tests/test_protocol_logger.c`, 38 kasus).
