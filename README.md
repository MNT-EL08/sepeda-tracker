# Position Tracker Sepeda Kampus

Tugas Besar **EL2008 Pemecahan Masalah dengan Pemrograman**
Institut Teknologi Bandung

Prototipe tracker berbasis **Arduino + modul GPS** untuk memantau pergerakan sepeda kampus secara *real-time* (1 Hz) agar tetap berada di dalam kawasan Kampus Ganesha. Jika sepeda terkonfirmasi keluar dari batas kampus (*geofence* poligonal), sistem mengaktifkan indikator *warning* dan memicu subsistem *emergency*, serta mencatat seluruh telemetri ke log CSV untuk dianalisis dan divisualisasikan pada program komputer.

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

- Membaca dan memvalidasi kalimat GPS NMEA (`$GPGGA` & `$GPRMC`) secara kontinu, termasuk toleransi terhadap data rusak dan kondisi *no-fix*.
- Memfilter derau sinyal GPS dan menolak lompatan posisi (*outlier gating*) berbasis batas kecepatan sepeda kampus.
- *Geofence* poligonal Kampus Ganesha yang dapat dikonfigurasi dengan konfirmasi keluar beruntun (*hysteresis*) untuk menekan *false alarm*.
- Pemicuan sinyal *warning* saat mendekati/baru keluar batas dan eskalasi *emergency* setelah melewati durasi konfirmasi.
- Pencatatan log CSV terstruktur (waktu, koordinat mentah & terfilter, status *fix*, jumlah satelit, HDOP, jarak ke tepi poligon, status *state machine*, *warning*, dan *emergency*).
- Pemantauan sisa SRAM mikrokontroler secara *runtime* (`#MEM_INIT`, `#MEM_MIN`, `#LOW_RAM`) tanpa alokasi memori dinamis.
- Portabilitas penuh antara mikrokontroler dan komputer melalui *Hardware Abstraction Layer* (`hal.h`) untuk simulasi *end-to-end* di PC.
- Program analisis berbasis C (`analyze_log`) untuk menghitung metrik sebaran CEP50/CEP95, distribusi status, dan mengekspor plot spasial `.svg` mandiri (serta opsi skrip `gnuplot` dan *replay* interaktif `tools/dashboard.html`).

---

## Anggota Tim & Pembagian Tugas

Kelompok 2 — Kelas K-01:

| Anggota | NIM | Subsistem | Modul utama |
|---|---|---|---|
| A: Arthur Cornelius Bangun | 13224055 | Akuisisi & validasi GPS | `gps_uart`, `nmea_parser`, `gps_validate` |
| B: Hamzah Abdul Rahim | 13224066 | Filter & penolakan lompatan | `filter`, `outlier_gate`, `geo_math` |
| C: Rafif Hilman Muhammad | 13224073 | Geofence, alert & emergency | `geofence`, `geo_polygon_data`, `alert`, `emergency_if` |
| D: Salman Santika Abdullah | 13224084 | Logging, protokol, HAL & program PC | `logger`, `protocol`, `memory_monitor`, `main_tracker`, `hal_arduino`, `pc/*` |

Rincian bukti kontribusi ada di [`CONTRIBUTIONS.md`](CONTRIBUTIONS.md).

---

## Arsitektur Sistem

```text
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
                                   |  CSV (via hal_log_write)
                                   v
               [Program PC: sim_tracker & analyze_log (SVG / Statistik)]
```

- **Siklus Eksekusi 1 Hz:** Setiap `1000 ms`, `tracker_step()` menjalankan urutan: baca UART → validasi NMEA → *outlier gating* & filter → evaluasi *geofence* & *state machine* → kontrol pin `WARNING`/`EMERGENCY` → tulis baris log CSV.
- **Portabilitas HAL (`hal.h`):** Seluruh modul inti C pada `Arduino/Tracker/src/` tidak memanggil API Arduino secara langsung, melainkan melalui antarmuka `hal.h` yang diimplementasikan oleh `hal_arduino.cpp` (untuk perangkat keras) dan `pc/hal_pc.c` (untuk simulator `sim_tracker` di PC).

Diagram lengkap (*flowchart* dan DFD) ada di folder [`docs/`](docs/).

---

## Struktur Repositori

```text
sepeda-tracker/
├── README.md
├── CONTRIBUTIONS.md
├── .gitignore
├── Arduino/
│   └── Tracker/
│       ├── Tracker.ino              # wrapper Arduino: setup() & loop()
│       └── src/
│           ├── common_types.h       # definisi struct & enum bersama
│           ├── config.h             # parameter sistem & justifikasi teknis
│           ├── hal.h                # kontrak Hardware Abstraction Layer
│           ├── hal_arduino.cpp      # implementasi HAL untuk Arduino
│           ├── main_tracker.c/.h    # orkestrator siklus 1 Hz (mode stub & integrasi)
│           ├── logger.c/.h          # pemformatan & pengiriman baris log CSV
│           ├── protocol.c/.h        # serialisasi & parser CSV toleran baris rusak
│           ├── memory_monitor.c/.h  # pemantauan SRAM bebas & deteksi low-RAM
│           ├── gps_uart.c/.h        # (Anggota A) pembacaan ring buffer UART GPS
│           ├── nmea_parser.c/.h     # (Anggota A) parser kalimat $GPGGA & $GPRMC
│           ├── gps_validate.c/.h    # (Anggota A) validasi fix, satelit, & HDOP
│           ├── filter.c/.h          # (Anggota B) filter posisi fixed-point
│           ├── outlier_gate.c/.h    # (Anggota B) penolakan lompatan kecepatan
│           ├── geo_math.c/.h        # (Anggota B) kalkulasi jarak & selisih waktu integer
│           ├── geofence.c/.h        # (Anggota C) uji titik dalam poligon
│           ├── geo_polygon_data.h   # (Anggota C) 12 titik batas Kampus Ganesha
│           ├── alert.c/.h           # (Anggota C) state machine warning/emergency
│           └── emergency_if.c/.h    # (Anggota C) antarmuka pin indikator emergency
├── pc/
│   ├── Makefile                     # otomasi build & test PC
│   ├── synth_gen.c                  # generator skenario uji NMEA & CSV sintetis
│   ├── hal_pc.c                     # implementasi HAL PC & runner sim_tracker
│   ├── log_reader.c/.h              # pembaca CSV toleran baris rusak & parser #MEM
│   ├── stats.c/.h                   # kalkulasi CEP50, CEP95, std dev, & latensi
│   ├── plot_export.c/.h             # generator plot spasial SVG mandiri & gnuplot
│   ├── analyze_log.c                # program CLI gabungan (reader + stats + plot)
│   └── live_viewer.html             # viewer Web Serial (live USB) & CSV replay di peta ITB Ganesha
├── tools/
│   └── dashboard.html               # viewer & replay interaktif offline di browser
├── data/
│   ├── input/                       # data uji NMEA sintetis (.nmea)
│   ├── output/                      # hasil log CSV & grafik spasial (.csv, .svg)
│   └── polygon/                     # koordinat batas Kampus Ganesha (ganesha.csv)
├── tests/
│   ├── test_filter.c                # unit test modul B (geo_math, outlier_gate, filter)
│   └── test_protocol_logger.c       # unit test modul D (protocol, logger, memory, stats)
└── docs/
    └── arsitektur_dfd.md            # DFD, flowchart sistem, & ringkasan evaluasi PC
```

---

## Perangkat Keras

| Komponen | Keterangan |
|---|---|
| Mikrokontroler | Arduino Uno / Nano (ATmega328P, 2 KB SRAM, 32 KB Flash) |
| Modul GPS | u-blox NEO-6M (UART 9600 bps, NMEA 0183) |
| Indikator Warning | LED kuning pada pin `PIN_WARNING` (`8` pada `config.h`) |
| Indikator Emergency | LED merah / buzzer pada pin `PIN_EMERGENCY` (`7` pada `config.h`) |
| Catu Daya & Logging | Power bank (operasi mandiri) atau koneksi USB ke laptop (perekaman log CSV) |

### Wiring Dasar

| Modul GPS | Arduino |
|---|---|
| VCC | 5V / 3.3V _(sesuai spesifikasi modul)_ |
| GND | GND |
| TX | Pin RX (`PIN_GPS_RX` = `4` pada `config.h`) |
| RX | Pin TX (`PIN_GPS_TX` = `3` pada `config.h`) |

> Seluruh definisi pin dan baud rate mengacu pada `Arduino/Tracker/src/config.h`.

---

## Cara Build & Upload (Arduino)

1. Pasang [Arduino IDE](https://www.arduino.cc/en/software).
2. Clone repositori:
   ```bash
   git clone https://github.com/MNT-EL08/sepeda-tracker.git
   ```
3. Buka file **`Arduino/Tracker/Tracker.ino`** di Arduino IDE. Seluruh file `.c`, `.h`, dan `.cpp` sudah tersimpan di dalam subfolder `src/` milik sketch sehingga otomatis ikut dikompilasi oleh Arduino IDE.
4. Untuk mengganti antara mode *stub* (uji kerangka) dan integrasi modul penuh A–C, atur makro di `Arduino/Tracker/src/main_tracker.h`:
   ```c
   #define TRACKER_USE_REAL_MODULES 1  /* 0 = mode stub, 1 = modul A, B, C aktif */
   ```
5. Pilih board dan port melalui **Tools → Board** dan **Tools → Port**, lalu klik **Upload**.
6. Buka **Serial Monitor** dengan baud rate **`115200`** (`PC_BAUD` di `config.h`) untuk memantau keluaran log CSV dan diagnostik memori.

---

## Cara Build & Jalankan (Program PC)

Kebutuhan: compiler C (`gcc`) dan `make` (atau `mingw32-make` di Windows). Visualisasi grafik utama langsung menghasilkan file `.svg` yang dapat dibuka di browser tanpa perlu memasang `gnuplot`.

### 1. Kompilasi Program PC

```bash
cd pc
make            # gunakan 'mingw32-make' jika memakai MinGW di Windows
make test       # kompilasi & jalankan unit test modul B dan modul D
```

Perintah di atas menghasilkan tiga program executable: `synth_gen`, `sim_tracker`, dan `analyze_log`.

### 2. Alur Simulasi & Analisis End-to-End

```bash
# 1. Bangkitkan data uji NMEA sintetis (stationary, cross, jump, nofix, corrupt)
./synth_gen --scenario cross --format nmea --samples 60 --out ../data/input/cross.nmea

# 2. Jalankan simulasi tracker 1 Hz di PC (NMEA -> CSV) dan pantau perubahan pin
./sim_tracker --in ../data/input/cross.nmea --out ../data/output/sim_cross.csv --pin-log

# 3. Analisis log CSV (CEP50/CEP95, distribusi state) dan ekspor plot spasial SVG
./analyze_log --in ../data/output/sim_cross.csv --poly ../data/polygon/ganesha.csv --svg ../data/output/plot_cross.svg
```

Opsi tambahan pada `analyze_log`:
- `--poly <polygon.csv>` : memuat koordinat poligon batas kampus dari file eksternal (default menggunakan poligon 12 titik `GEO_GANESHA_POLY` dari `geo_polygon_data.h`).
- `--gp <output.gp>` : mengekspor berkas `.dat` dan skrip `.gp` apabila ingin merender grafik menggunakan `gnuplot`.
- **Viewer Interaktif Offline:** Buka `tools/dashboard.html` di browser dan muat file `.csv` hasil simulasi/lapangan untuk memutar animasi lintasan dan perubahan status secara interaktif.

---

## Format Data Log

Setiap baris data CSV merepresentasikan satu epoch (1 Hz) yang diformat oleh `protocol.c` dan dikirim oleh `logger.c`:

| Kolom | Tipe | Keterangan |
|---|---|---|
| `t` | `uint32` | Waktu relatif / UTC dalam detik (`t_sec`) |
| `lat_raw`, `lon_raw` | `int32` | Koordinat mentah GPS dalam mikro-derajat ($10^{-6}$ derajat $\approx 0{,}11\text{ m}$) |
| `lat_filt`, `lon_filt` | `int32` | Koordinat setelah *outlier gating* dan *filtering* (mikro-derajat) |
| `fix` | `uint8` | Kualitas *fix* GPS (`0` = no fix, `1` = GPS SPS, `2` = DGPS) |
| `sats` | `uint8` | Jumlah satelit yang digunakan |
| `hdop` | `uint16` | Nilai HDOP dikali 10 (misal `12` berarti HDOP `1,2`) |
| `state` | `uint8` | Status *state machine* (`0`=INIT, `1`=NO_FIX, `2`=INSIDE, `3`=NEAR_BOUNDARY, `4`=OUTSIDE_PENDING, `5`=OUTSIDE_CONFIRMED) |
| `dist_edge` | `int16` | Jarak bertanda ke tepi poligon dalam meter (`+` di dalam, `-` di luar) |
| `warning` | `uint8` | Status peringatan (`1` jika aktif, `0` jika tidak) |
| `emergency` | `uint8` | Status darurat (`1` jika terpicu, `0` jika tidak) |

Contoh keluaran log (termasuk baris komentar diagnostik `#` dari `memory_monitor.c`):

```csv
#MEM_INIT,65535
t,lat_raw,lon_raw,lat_filt,lon_filt,fix,sats,hdop,state,dist_edge,warning,emergency
36000,-6891513,107610697,-6891513,107610697,1,8,12,2,160,0,0
36001,-6891523,107610713,-6891515,107610699,1,8,12,2,159,0,0
#MEM_MIN,65535
#MEM_LAST,65535
```
_(Nilai `65535` muncul saat simulasi di PC; pada Arduino AVR nilainya berupa sisa SRAM bebas dalam byte.)_

---

## Konfigurasi

Seluruh parameter sistem tersimpan terpusat di `Arduino/Tracker/src/config.h` beserta komentar justifikasinya:

| Parameter | Nilai Awal | Keterangan |
|---|---|---|
| `GPS_BAUD` | `9600` | Baud rate standar modul GPS NEO-6M |
| `PC_BAUD` | `115200` | Baud rate komunikasi log CSV ke PC |
| `GPS_UPDATE_HZ` | `1` | Frekuensi pemrosesan utama (1 siklus/detik) |
| `MIN_SATS` | `4` | Jumlah satelit minimal untuk posisi 3D yang valid |
| `HDOP_MAX_X10` | `50` | Batas maksimum HDOP (`5,0`) sebelum sampel ditolak |
| `GATE_MAX_SPEED_CMPS` | `1000` | Batas kecepatan wajar sepeda kampus (`10,0 m/s` atau `36 km/jam`) |
| `EMA_ALPHA_Q8` | `77` | Koefisien *Exponential Moving Average* (`77/256 ≈ 0,30`) |
| `GEO_MARGIN_M` | `8` | Jarak ambang zona mendekati batas poligon (`8 m`) |
| `N_OUTSIDE_CONFIRM` | `5` | Jumlah sampel beruntun di luar batas sebelum konfirmasi |
| `N_INSIDE_CONFIRM` | `3` | Jumlah sampel beruntun di dalam batas untuk hysteresis |
| `EMERGENCY_DELAY_S` | `10` | Jeda waktu peringatan sebelum eskalasi ke status *emergency* |
| `NOFIX_TIMEOUT_S` | `10` | Batas waktu kehilangan sinyal sebelum masuk status `TS_NO_FIX` |
| `MEM_FREE_MIN_BYTES` | `300` | Ambang peringatan sisa SRAM bebas di Arduino |

### Mengubah Poligon Geofence

Titik sudut batas Kampus Ganesha didefinisikan secara berurutan (keliling poligon) dalam satuan mikro-derajat pada `Arduino/Tracker/src/geo_polygon_data.h` (dan salinan CSV di `data/polygon/` untuk pemetaan di PC).

---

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

---

## Alur Kerja Git

1. Selalu jalankan `git pull origin main` sebelum memulai perubahan.
2. Bekerja pada branch fitur masing-masing anggota:
   - `feat/A-parser`
   - `feat/B-filter`
   - `feat/C-geofence`
   - `feat/D-logger-pc`
3. Lakukan *commit* menggunakan akun GitHub masing-masing dengan pesan yang deskriptif.
4. Gabungkan perubahan ke `main` melalui **Pull Request (PR)** yang telah di-*review* oleh minimal satu anggota tim lain.
5. Pastikan file hasil kompilasi (`*.o`, `*.elf`, `*.exe`, `synth_gen`, `sim_tracker`, `analyze_log`) tercantum di `.gitignore` dan tidak ikut di-*commit*.

---

## Keterbatasan

- Akurasi dan waktu *cold start* GPS menurun di bawah atap/gedung tinggi, kanopi pohon lebat, atau saat cuaca hujan deras.
- Tanpa sensor inersia (IMU/odometer), sistem hanya menahan (*hold*) posisi terakhir maksimal `10 s` saat *no-fix* singkat dan tidak dapat melakukan *dead reckoning*.
- Kombinasi filter Median-5 + EMA ($\alpha = 0{,}30$) serta konfirmasi keluar `N_OUTSIDE_CONFIRM = 5` menghasilkan latensi deteksi keluar batas sekitar `8 s` (dan `18 s` untuk *emergency*).
- Perekaman log lapangan dialirkan melalui Serial USB (`115200 bps`) ke laptop demi menjaga sisa SRAM Arduino Uno tetap aman (`832 B` bebas), belum menggunakan penyimpanan microSD mandiri.

---

## Tautan

| Item | Lokasi / Tautan |
|---|---|
| Laporan / DFD / Flowchart | [`docs/arsitektur_dfd.md`](docs/arsitektur_dfd.md) |
| Slide Presentasi | _(isi tautan)_ |
| Video Demo (maks. 10 menit) | _(isi tautan)_ |

---

## Informasi Pengumpulan

- **Pengumpulan Berkas:** Edunex, paling lambat **16 Desember 2026 pukul 23.59 WIB** (1 berkas ZIP per kelompok).
- **Presentasi & Demo Individu:** **17 Desember 2026**, pukul 12.30–15.30 WIB.
