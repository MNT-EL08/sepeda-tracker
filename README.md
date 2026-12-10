# Position Tracker Sepeda Kampus

Tugas Besar **EL2008 Pemecahan Masalah dengan Pemrograman**
Institut Teknologi Bandung

Prototipe tracker berbasis **Arduino + modul GPS** untuk memantau sepeda kampus agar tetap berada di dalam Kampus Ganesha. Jika sepeda terkonfirmasi keluar dari batas kampus (geofence poligonal), sistem memberikan warning dan memicu subsistem emergency. Data dari tracker disimpan dan divisualisasikan oleh program komputer.

---

## Daftar Isi

1. [Fitur](#fitur)
2. [Anggota Tim & Pembagian Tugas](#anggota-tim--pembagian-tugas)
3. [Arsitektur Sistem](#arsitektur-sistem)
4. [Struktur Repositori](#struktur-repositori)
5. [Perangkat Keras](#perangkat-keras)
6. [Cara Build & Upload (Arduino)](#cara-build--upload-arduino)
7. [Cara Build & Jalankan (Program PC)](#cara-build--jalankan-program-pc)
8. [Format Data Log](#format-data-log)
9. [Konfigurasi](#konfigurasi)
10. [Pengujian](#pengujian)
11. [Aturan Kode](#aturan-kode)
12. [Alur Kerja Git](#alur-kerja-git)
13. [Keterbatasan](#keterbatasan)
14. [Tautan](#tautan)

---

## Fitur

- Membaca dan memvalidasi data GPS (NMEA) secara kontinu, termasuk data rusak dan kondisi *no-fix*.
- Memfilter derau dan menolak lompatan posisi yang tidak wajar.
- Geofence poligonal Kampus Ganesha yang dapat dikonfigurasi.
- Notifikasi (warning) dan trigger emergency saat sepeda terkonfirmasi di luar kampus.
- Penyimpanan data: waktu, koordinat mentah dan terfilter, status fix, status geofence, warning, dan trigger emergency.
- Penanganan keterbatasan memori dan input tidak lengkap tanpa mengganggu kinerja sistem.
- Program komputer (C) untuk membaca log, menghitung statistik, dan membuat plot spasial.

---

## Anggota Tim & Pembagian Tugas

> Isi nama dan NIM sesuai kelompok.

| Anggota | NIM | Subsistem | Modul utama |
|---|---|---|---|
| A: _(nama)_ | _(NIM)_ | Akuisisi & validasi GPS | `gps_uart`, `nmea_parser`, `gps_validate` |
| B: _(nama)_ | _(NIM)_ | Filter & penolakan lompatan | `filter`, `outlier_gate`, `geo_math` |
| C: _(nama)_ | _(NIM)_ | Geofence, alert & emergency | `geofence`, `alert`, `emergency_if` |
| D: _(nama)_ | _(NIM)_ | Logging, protokol & program PC | `logger`, `protocol`, `memory_monitor`, `main_tracker`, `pc/*` |

Rincian bukti kontribusi ada di [`CONTRIBUTIONS.md`](CONTRIBUTIONS.md).

---

## Arsitektur Sistem

```
[Modul GPS] --UART NMEA--> [Akuisisi & Validasi]
                                   |  GpsFix
                                   v
                          [Filter & Outlier Rejection]
                                   |  FilteredPos
                                   v
                          [Geofence & Alert/Emergency]
                                   |  GeoResult
                                   v
                          [Logging & Protokol Serial]
                                   |  CSV
                                   v
                          [Program PC: statistik & plot spasial]
```

Siklus berjalan pada **1 Hz**: baca → validasi → filter → geofence → alert → log.

Diagram lengkap (flowchart dan DFD) ada di folder [`docs/`](docs/).

---

## Struktur Repositori

```
sepeda-tracker/
├── README.md
├── CONTRIBUTIONS.md
├── .gitignore
├── arduino/
│   ├── tracker/
│   │   └── tracker.ino          # wrapper saja: setup() & loop()
│   ├── src/
│   │   ├── common_types.h       # struct bersama
│   │   ├── gps_uart.c/.h
│   │   ├── nmea_parser.c/.h
│   │   ├── gps_validate.c/.h
│   │   ├── filter.c/.h
│   │   ├── outlier_gate.c/.h
│   │   ├── geo_math.c/.h
│   │   ├── geofence.c/.h
│   │   ├── geo_polygon_data.h   # titik polygon (PROGMEM)
│   │   ├── alert.c/.h
│   │   ├── emergency_if.c/.h
│   │   ├── logger.c/.h
│   │   ├── protocol.c/.h
│   │   ├── memory_monitor.c/.h
│   │   └── main_tracker.c/.h
│   └── config/
│       └── config.h             # semua parameter + justifikasi
├── pc/
│   ├── log_reader.c
│   ├── stats.c
│   ├── plot_export.c
│   ├── synth_gen.c
│   └── Makefile
├── data/
│   ├── input/                   # NMEA rekaman & data sintetis
│   ├── output/                  # log CSV hasil
│   └── polygon/                 # titik batas kampus
├── tests/                       # skenario & skrip uji
└── docs/                        # laporan, flowchart, DFD
```

---

## Perangkat Keras

| Komponen | Keterangan |
|---|---|
| Arduino | _(tulis tipe, mis. Uno / Nano)_ |
| Modul GPS | _(tulis tipe, mis. NEO-6M)_ |
| Indikator emergency | LED / buzzer pada pin _(isi)_ |
| Penyimpanan (opsional) | Modul SD card _(jika dipakai)_ |

### Wiring dasar

| Modul GPS | Arduino |
|---|---|
| VCC | 5V / 3.3V _(sesuai modul)_ |
| GND | GND |
| TX | Pin RX _(isi)_ |
| RX | Pin TX _(isi)_ |

> Sesuaikan nomor pin dengan `arduino/config/config.h`.

---

## Cara Build & Upload (Arduino)

1. Install [Arduino IDE](https://www.arduino.cc/en/software).
2. Clone repo:
   ```bash
   git clone https://github.com/MNT-EL08/sepeda-tracker.git
   ```
3. Buka `arduino/tracker/tracker.ino` di Arduino IDE.
4. Pilih board dan port: **Tools → Board** dan **Tools → Port**.
5. Pastikan file di `arduino/src/` dan `arduino/config/` terbaca oleh sketch (lihat catatan di bawah).
6. Klik **Upload**.
7. Buka **Serial Monitor** dengan baud rate sesuai `config.h` untuk melihat keluaran.

> **Catatan:** Arduino IDE hanya mengompilasi file `.c`/`.h` yang berada di folder sketch atau di dalam subfolder `src/` milik sketch. Jika file tidak terbaca, salin atau pindahkan folder `src/` dan `config/` ke dalam `arduino/tracker/`, lalu sesuaikan path `#include`.

---

## Cara Build & Jalankan (Program PC)

Kebutuhan: compiler C (`gcc`) dan `make`. Untuk plot: [gnuplot](http://www.gnuplot.info/).

```bash
cd pc
make
```

Contoh penggunaan _(sesuaikan dengan implementasi)_:

```bash
# 1. Buat data sintetis
./synth_gen --scenario jump --out ../data/input/jump.nmea

# 2. Baca log dan hitung statistik
./log_reader ../data/output/run1.csv

# 3. Ekspor data plot spasial, lalu gambar dengan gnuplot
./plot_export ../data/output/run1.csv ../data/output/run1_plot.dat
gnuplot -e "plot '../data/output/run1_plot.dat' using 1:2 with lines"
```

---

## Format Data Log

File CSV, satu baris per sampel:

| Kolom | Isi |
|---|---|
| `waktu` | Waktu sampel (UTC) |
| `lat_raw`, `lon_raw` | Koordinat mentah |
| `lat_filt`, `lon_filt` | Koordinat terfilter |
| `fix` | Status fix (0 = no fix, 1 = GPS, 2 = DGPS) |
| `geofence` | 1 = di dalam, 0 = di luar |
| `warning` | 1 jika warning aktif |
| `emergency` | 1 jika emergency terpicu |

Contoh header:

```
waktu,lat_raw,lon_raw,lat_filt,lon_filt,fix,geofence,warning,emergency
```

> Koordinat disimpan sebagai bilangan bulat dalam **mikro-derajat** (1e-6 derajat ≈ 0,11 m) untuk presisi dan hemat memori. Sesuaikan jika format akhir berbeda.

---

## Konfigurasi

Semua parameter berada di `arduino/config/config.h`, masing-masing dengan komentar justifikasi.

| Parameter | Nilai awal | Keterangan |
|---|---|---|
| Baud rate GPS | 9600 | Default modul GPS umum |
| Update rate | 1 Hz | Cukup untuk jalan kaki/sepeda |
| Satelit minimum | ≥ 4 | Syarat solusi posisi yang layak |
| HDOP maksimum | ≤ 5,0 | Di atas ini error posisi terlalu besar |
| Batas kecepatan gating | ~10 m/s | Di atas kecepatan wajar sepeda kampus |
| EMA α | 0,3 | Kompromi derau vs lag |
| Konfirmasi di luar (N) | 5 sampel | Menekan false warning |
| Timeout no-fix | 10 s | Batas sebelum status NO_FIX |

> Nilai di atas adalah nilai awal dan diperbarui setelah pengujian. Justifikasi final ada di laporan.

### Mengubah polygon geofence

Edit titik batas di `arduino/src/geo_polygon_data.h` (urutan titik berurutan mengelilingi kampus, format mikro-derajat). Referensi titik ada di `data/polygon/`.

---

## Pengujian

| No | Pengujian | Tujuan |
|---|---|---|
| 1 | Uji stasioner | Bandingkan sebaran data mentah vs terfilter |
| 2 | Uji dekat batas & melintasi batas | Ukur false warning dan keterlambatan deteksi |
| 3 | Uji data rusak, lompatan, hilang fix | Memastikan sistem tetap stabil (data rekaman/sintetis) |
| 4 | Evaluasi memori & visualisasi | Pemakaian SRAM/flash, ketepatan status, plot spasial |

Data uji ada di `data/` dan skenario di `tests/`. Pengujian lapangan dilakukan dengan aman: tracker dibawa berjalan kaki atau dengan sepeda pribadi.

---

## Aturan Kode

- Logika inti ditulis dalam **bahasa C**, modular dalam beberapa file `.c` dan `.h`.
- File `.ino` hanya sebagai **wrapper**.
- **Semua fungsi bertipe `void`**. Hasil dikembalikan lewat pointer ke struct, contoh:
  ```c
  void filter_update(FilterState *st, const GpsFix *in, FilteredPos *out);
  ```
- Tidak memakai `malloc` dan `String` di sisi Arduino (hemat RAM, hindari fragmentasi).
- Setiap nilai variabel, algoritma, dan batasan harus memiliki **justifikasi** (komentar di `config.h` dan di laporan).

---

## Alur Kerja Git

1. Selalu `git pull` sebelum mulai bekerja.
2. Kerja di branch masing-masing:
   - `feat/A-parser`
   - `feat/B-filter`
   - `feat/C-geofence`
   - `feat/D-logger-pc`
3. Commit atas **akun GitHub masing-masing**, dengan pesan yang jelas, contoh: `parser: tambah cek checksum XOR`.
4. Gabungkan ke `main` lewat **Pull Request** yang direview minimal satu anggota lain.
5. Jangan commit file hasil kompilasi (`.o`, `.elf`, `.exe`) dan file berukuran besar.

---

## Keterbatasan

_(Diisi setelah pengujian. Contoh topik: akurasi GPS di dekat gedung, keterlambatan konfirmasi geofence, batas memori Arduino, ketergantungan pada fix satelit.)_

---

## Tautan

| Item | Tautan |
|---|---|
| Laporan | `docs/` |
| Slide presentasi | _(isi)_ |
| Video presentasi (maks. 10 menit) | _(isi)_ |

---

## Informasi Pengumpulan

- Pengumpulan: Edunex, paling lambat **16 Desember 2026 pukul 23.59 WIB** (1 berkas ZIP per kelompok).
- Presentasi individu: **17 Desember 2026**, 12.30-15.30 WIB.
