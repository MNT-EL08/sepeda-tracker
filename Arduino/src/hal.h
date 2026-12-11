/*
 * hal.h - Hardware Abstraction Layer.
 *
 * Tujuan: kode inti (parser, filter, geofence, logger, main_tracker) ditulis
 * dalam C murni dan IDENTIK di Arduino maupun PC. Semua akses perangkat keras
 * lewat fungsi di bawah ini.
 *
 * Implementasi (dibuat Anggota D):
 *   - Arduino : hal_arduino.cpp  (memakai Serial/SoftwareSerial, digitalWrite;
 *               boleh C++ karena hanya pembungkus tipis; dipanggil via extern "C")
 *   - PC      : pc/hal_pc.c      (membaca file NMEA / stdin, mensimulasikan
 *               waktu, menulis log ke stdout/file)
 *
 * Semua fungsi bertipe void (aturan tugas); hasil lewat pointer.
 */
#ifndef HAL_H
#define HAL_H

#include <stdint.h>
#include "config.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ---- Akses data PROGMEM (polygon) ---------------------------------
 * AVR: data di flash, harus dibaca dengan pgm_read_*.
 * PC : data biasa di RAM. Makro (bukan fungsi), jadi tidak melanggar aturan void.
 *
 * Contoh:
 *   static const int32_t poly_x[] GEO_PROGMEM = { ... };
 *   int32_t v = GEO_READ_I32(&poly_x[i]);
 */
#if defined(__AVR__)
  #include <avr/pgmspace.h>
  #define GEO_PROGMEM        PROGMEM
  #define GEO_READ_I32(addr) ((int32_t)pgm_read_dword(addr))
  #define GEO_READ_I16(addr) ((int16_t)pgm_read_word(addr))
#else
  #define GEO_PROGMEM
  #define GEO_READ_I32(addr) (*(addr))
  #define GEO_READ_I16(addr) (*(addr))
#endif

/* ---- Inisialisasi ------------------------------------------------- */
/* Buka UART GPS (GPS_BAUD) dan serial ke PC (PC_BAUD), set mode pin. */
void hal_init(void);

/* ---- UART GPS (NON-BLOCKING) --------------------------------------
 * Ambil satu byte jika tersedia.
 *   *got = 1 dan *byte terisi, atau *got = 0 jika tidak ada data.
 * Pada PC: baca dari file NMEA; *got = 0 saat EOF. */
void hal_uart_read_byte(uint8_t *byte, uint8_t *got);

/* ---- Waktu --------------------------------------------------------- */
/* Milidetik sejak mulai (millis() di Arduino; waktu simulasi di PC). */
void hal_millis(uint32_t *ms);

/* ---- Output ke PC (serial/log) -------------------------------------
 * Kirim len byte dari buf. Boleh memblokir sebentar (lihat PC_BAUD). */
void hal_log_write(const char *buf, uint16_t len);

/* ---- Pin keluaran (level: 0 = LOW, 1 = HIGH) ----------------------- */
void hal_emergency_set(uint8_t level);   /* PIN_EMERGENCY */
void hal_warning_set(uint8_t level);     /* PIN_WARNING (LED/buzzer) */

/* ---- Memori -------------------------------------------------------- */
/* SRAM bebas saat ini (byte). Arduino AVR: selisih stack pointer dan heap/bss.
 * PC: isi dengan 0xFFFF (tidak relevan). */
void hal_free_ram(uint16_t *bytes);

#ifdef __cplusplus
}
#endif

#endif /* HAL_H */