# Position Tracker Sepeda Kampus

Tugas Besar **EL2008 Pemecahan Masalah dengan Pemrograman**
Institut Teknologi Bandung

## Fitur

1. Sistem dapat membaca dan memvalidasi data GPS secara kontinu, termasuk menangani data 
rusak dan kondisi no-fix. 
2. Sistem mampu memfilter data untuk mengurangi derau dan menolak lompatan posisi yang 
tidak wajar. 
3. Sistem mampu menentukan atau mengkonfigurasi batas Kampus Ganesha sebagai geofence 
poligonal. 
4. Sistem mampu memberikan notifikasi ketika sepeda terkonfirmasi berada di luar kampus. 
5. Sistem dapat menyimpan data yang minimal memuat waktu, koordinat mentah dan terfilter, 
status fix, status geofence, warning, dan trigger emergency.  
6. Sistem harus menangani beberapa permasalahan: keterbatasan memori, input yang tidak 
lengkap, atau yang lainnya, tanpa mengganggu kinerja sistem. 

---

## Anggota Tim & Pembagian Tugas

Kelompok 2 — Kelas K-01:

| Anggota | NIM | Subsistem | Modul utama |
|---|---|---|---|
| A: Arthur Cornelius Bangun | 13224055 | Akuisisi & validasi GPS | `gps_uart`, `nmea_parser`, `gps_validate` |
| B: Hamzah Abdul Rahim | 13224066 | Filter & penolakan lompatan | `filter`, `outlier_gate`, `geo_math` |
| C: Rafif Hilman Muhammad | 13224073 | Geofence, alert & emergency | `geofence`, `geo_polygon_data`, `alert`, `emergency_if` |
| D: Salman Santika Abdullah | 13224084 | Logging, protokol, HAL & program PC | `logger`, `protocol`, `memory_monitor`, `main_tracker`, `hal_arduino`, `pc/*` |


## Pengujian

| No | Skenario Pengujian | File Data Uji | Tujuan Evaluasi |
|---|---|---|---|
| 1 | Uji stasioner (simulasi & lapangan) | `data/input/stationary.nmea`, `data/output/real_stationary.csv` | Membandingkan CEP50, CEP95, RMS, dan peredaman *jitter* posisi mentah vs terfilter |
| 2 | Uji dekat & melintasi batas (simulasi & lapangan) | `data/input/cross.nmea`, `data/output/real_near_boundary.csv`, `data/output/real_cross.csv` | Mengukur *false warning* (0 kali pada 1–4 m) dan latensi deteksi (8 s Warning, 18 s Emergency pada 3 siklus) |
| 3 | Uji lompatan & hilang sinyal | `data/input/jump.nmea`, `data/input/nofix.nmea` | Memverifikasi penolakan *outlier* kecepatan dan transisi status `hold` → `TS_NO_FIX` |
| 4 | Uji data rusak & integritas log | `data/input/corrupt.nmea`, `data/output/test_corrupt_log.csv` | Memastikan parser NMEA dan `log_reader` tidak *crash* saat menerima baris terpotong/rusak |
| 5 | Evaluasi memori & visualisasi | `data/output/*.csv`, `data/output/*.svg` | Memantau Flash (81%), SRAM statis (46%), free SRAM runtime (`832 B`), dan plot spasial |

---

## Aturan Kode

- Logika inti ditulis dalam **bahasa C** standar (`C99`), terstruktur secara modular dalam pasangan file `.c` dan `.h`.
- File `Tracker.ino` hanya berfungsi sebagai *wrapper* tipis untuk memanggil `tracker_init()` dan `tracker_step()`.
- **Seluruh fungsi bertipe `void`**; nilai keluaran dan status dikembalikan melalui parameter pointer.
- Dilarang menggunakan `malloc`/`free`, objek `String`, maupun operasi `float` berat di sisi firmware Arduino untuk mencegah fragmentasi heap dan menghemat SRAM.
- Setiap konstanta dan ambang batas pada `config.h` wajib disertai komentar justifikasi teknis.

