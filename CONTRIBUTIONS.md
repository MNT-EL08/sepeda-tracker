# Catatan Kontribusi Anggota

Dokumen ini merangkum pembagian subsistem, berkas yang dikerjakan, serta riwayat kontribusi pada repositori `sepeda-tracker`.

> **Catatan:** Lengkapi kolom **Nama** dan **NIM** masing-masing anggota sebelum pengumpulan akhir.

| Peran | Nama | NIM | Akun Git / Commit | Subsistem & Berkas Utama |
|---|---|---|---|---|
| **Anggota A** | _(isi nama)_ | _(isi NIM)_ | `thur055` | Akuisisi & validasi GPS: `gps_uart.c/.h`, `nmea_parser.c/.h`, `gps_validate.c/.h`, wrapper `Tracker.ino` |
| **Anggota B** | _(isi nama)_ | _(isi NIM)_ | `Hamzah Abdul Rahim` (`hamdulr`) | Filter & penolakan lompatan: `filter.c/.h`, `outlier_gate.c/.h`, `geo_math.c/.h`, `tests/test_filter.c`, integrasi akhir |
| **Anggota C** | _(isi nama)_ | _(isi NIM)_ | `Rafif Hilman Muhammad` | Geofence & alert/emergency: `geofence.c/.h`, `geo_polygon_data.h`, `alert.c/.h`, `emergency_if.c/.h` |
| **Anggota D** | _(isi nama)_ | _(isi NIM)_ | `MNT-EL08` | Kontrak HAL/protokol/logger/PC: `common_types.h`, `config.h`, `hal.h`, `hal_arduino.cpp`, `logger.c/.h`, `protocol.c/.h`, `memory_monitor.c/.h`, `main_tracker.c/.h`, `pc/*`, `data/*`, `tests/test_protocol_logger.c`, `tools/dashboard.html`, `docs/arsitektur_dfd.md`, `README.md` |

## Ringkasan Aktivitas Per Anggota

- **Anggota A:** Mengimplementasikan pembacaan ring-buffer UART non-blocking, parser NMEA `$GPGGA`/`$GPRMC` tanpa `malloc`, verifikasi checksum XOR, serta validasi status fix/satelit/HDOP.
- **Anggota B:** Mengimplementasikan perhitungan jarak & selisih waktu integer (`geo_math`), quality & speed gating dengan re-anchor (`outlier_gate`), filter median-5 + EMA Q8 (`filter`), serta unit test `tests/test_filter.c`.
- **Anggota C:** Mengkalibrasi 12 titik poligon Kampus Ganesha (`geo_polygon_data.h`), mengimplementasikan *ray casting* + jarak tepi integer (`geofence`), hysteresis konfirmasi keluar/masuk, serta modul `alert` & `emergency_if`.
- **Anggota D:** Menyusun kontrak bersama & `config.h`, implementasi HAL Arduino/PC, logger ring-buffer, serialisasi/parser CSV toleran baris rusak, pemantau SRAM runtime, program simulasi & analisis PC (`synth_gen`, `sim_tracker`, `analyze_log`), grafik SVG, *replay dashboard* HTML offline, DFD/flowchart, serta unit test modul D (`tests/test_protocol_logger.c`).
