# Arsitektur Sistem, DFD, Flowchart & Dokumentasi Subsistem D

Dokumen ini merangkum diagram alur data (DFD), diagram alir sistem (*flowchart*), kontrak protokol logging, serta hasil simulasi end-to-end program PC untuk proyek **Position Tracker Sepeda Kampus** (EL2008).

---

## 1. Data Flow Diagram (DFD)

### 1.1 DFD Level 0 (Context Diagram)

```mermaid
flowchart LR
    GPS["Modul GPS u-blox NEO-6M"] -- "Kalimat NMEA ($GPGGA, $GPRMC)" --> SYS["Sistem Position Tracker (Arduino + PC)"]
    SYS -- "Sinyal digital HIGH/LOW" --> LED["LED/Buzzer Warning & Emergency"]
    SYS -- "Stream CSV + Diagnostik #MEM" --> PC["Program Analisis PC (analyze_log / dashboard.html)"]
```

### 1.2 DFD Level 1 (Subsistem A → B → C → D)

```mermaid
flowchart TD
    UART["HAL UART (hal_uart_read_byte)"] --> A["1.0 Akuisisi & Validasi (A)<br/>gps_uart, nmea_parser, gps_validate"]
    A -- "GpsFix (lat_e6, lon_e6, fix, sats, hdop)" --> B["2.0 Filter & Outlier Gate (B)<br/>outlier_gate, geo_math, filter"]
    B -- "FilteredPos (valid, held, no_fix)" --> C["3.0 Geofence & Alert (C)<br/>geofence, alert, emergency_if"]
    POLY[("geo_polygon_data.h (PROGMEM)")] --> C
    C -- "GeoResult (state, dist_edge_m, warning, emergency)" --> D["4.0 Logger & Protokol (D)<br/>main_tracker, logger, protocol, memory_monitor"]
    C -- "Level pin" --> PIN["HAL Pin (PIN_WARNING, PIN_EMERGENCY)"]
    D -- "CSV + #MEM_*" --> HAL_LOG["HAL Serial / File (hal_log_write)"]
    HAL_LOG --> PC["5.0 Analisis PC (D)<br/>log_reader -> stats -> plot_export"]
```

---

## 2. Flowchart Siklus Utama (`tracker_step` 1 Hz)

```mermaid
flowchart TD
    S(["Mulai tracker_step()"]) --> POLL["Polling byte UART non-blocking<br/>gps_uart_poll(&current_fix)"]
    POLL --> TICK{"Selisih waktu >= 1000 ms?"}
    TICK -- "Tidak" --> RET(["Kembali ke loop()"])
    TICK -- "Ya" --> VAL["gps_validate(&current_fix)"]
    VAL --> FILT["filter_update() -> filtered_pos"]
    FILT --> GEO["geofence_update() -> geo_res"]
    GEO --> OUT["Update alert_update(), emergency_if_update(),<br/>hal_warning_set(), hal_emergency_set()"]
    OUT --> LOG["Susun LogRecord -> logger_log_now()<br/>(ring buffer 4 slot -> serial CSV)"]
    LOG --> MEM["mem_mon_sample()<br/>(cek free RAM < 300 B -> #LOW_RAM)"]
    MEM --> RST["Reset current_fix untuk epoch berikutnya"]
    RST --> RET
```

---

## 3. Desain Subsistem D (Logging, Protokol, HAL & Program PC)

### 3.1 Kontrak HAL (`hal.h`)
Seluruh modul inti di `Arduino/Tracker/src/` bersifat C99 murni dan tidak memanggil API Arduino secara langsung. Pertukaran perangkat keras dilakukan melalui:
- `Arduino/Tracker/src/hal_arduino.cpp` (`SoftwareSerial` 9600 bps ke GPS, `Serial` 115200 bps ke PC, `digitalWrite`, serta pembacaan free SRAM AVR via `__brkval` & stack pointer).
- `pc/hal_pc.c` (membaca berkas `.nmea`, mensimulasikan waktu `1000 ms` per pasang `$GPGGA`+`$GPRMC`, melaporkan perubahan pin saat `--pin-log`, serta mengisi `hal_free_ram = 0xFFFF`).

### 3.2 Format Protokol CSV (`protocol.c` & `config.h`)
Header CSV (`LOG_CSV_HEADER`):
```text
t,lat_raw,lon_raw,lat_filt,lon_filt,fix,sats,hdop,state,dist_edge,warning,emergency
```
Baris diagnostik sistem diawali karakter `#` agar terpisah dari record telemetri:
- `#MEM_INIT,<bytes>` — sisa SRAM awal setelah inisialisasi
- `#LOW_RAM,<bytes>` — peringatan saat sisa SRAM < `MEM_FREE_MIN_BYTES` (`300` byte), dilengkapi anti-spam
- `#MEM_MIN,<bytes>` dan `#MEM_LAST,<bytes>` — ringkasan pemakaian SRAM minimum dan terakhir

### 3.3 Ring Buffer & Pemantauan Memori
- `LoggerState` menyimpan `LOG_RING_SLOTS = 4` record secara statis (~130 byte). Jika penuh, slot tertua ditimpa (`dropped_count++`) agar posisi terbaru dan status `emergency` tidak hilang.
- `LOG_MODE_SERIAL = 1` dipilih karena pustaka SD card di Arduino Uno membutuhkan >= 700 byte SRAM dari total 2048 byte.
- Representasi koordinat *fixed-point* `int32_t` ($10^{-6}$ derajat $\approx 0{,}11\text{ m}$) dipilih karena `float` 32-bit pada AVR hanya memiliki ~7 digit signifikan ($\sim 1\text{ m}$ galat kuantisasi pada bujur $107{,}6^\circ$).

---

## 4. Hasil Pengujian Simulasi PC (`sim_tracker` + `analyze_log`)

Seluruh skenario dijalankan pada `pc/sim_tracker` dengan modul A–B–C–D aktif (`TRACKER_USE_REAL_MODULES = 1`) dan poligon `data/polygon/ganesha.csv`:

| Skenario (`data/input/`) | Epoch Valid | CEP50 Mentah → Terfilter | CEP95 Mentah → Terfilter | Status Geofence / Alert | Berkas Output (`data/output/`) |
|---|---|---|---|---|---|
| `stationary.nmea` | 120 | 2,14 m → 0,93 m | 3,42 m → 1,57 m | 120 `TS_TRACKING_INSIDE`, 0 warning/emergency | `sim_stationary.csv`, `plot_stationary.svg` |
| `cross.nmea` | 60 | — *(bergerak)* | — *(bergerak)* | 20 `INSIDE`, 3 `NEAR_BOUNDARY`, 4 `OUTSIDE_PENDING`, 33 `OUTSIDE_CONFIRMED` (`WARNING=33`, `EMERGENCY=23`) | `sim_cross.csv`, `plot_cross.svg` |
| `jump.nmea` | 60 | 28,16 m → 29,22 m | 77,45 m → 49,14 m | Spike maks 682,89 m ditolak (terfilter maks 54,82 m), 0 false alarm | `sim_jump.csv`, `plot_jump.svg` |
| `nofix.nmea` | 60 (41 fix, 19 no-fix) | — | — | Hold selama no-fix <= 10 s, transisi ke `TS_NO_FIX` (5 epoch), 0 emergency palsu | `sim_nofix.csv`, `plot_nofix.svg` |
| `corrupt.nmea` | 53 (15 fix, 38 no-fix) | — | — | Parser & `log_reader` tetap stabil (0 baris CSV rusak, tidak crash) | `sim_corrupt.csv`, `plot_corrupt.svg` |

Unit test mandiri:
- `tests/test_filter.c`: **34 pass, 0 fail**
- `tests/test_protocol_logger.c`: **38 pass, 0 fail**
