/*
 * logger.h - Manajemen ring buffer log dan pengiriman record CSV via HAL.
 *
 * Aturan tugas:
 *  - Semua fungsi bertipe void (hasil dikembalikan lewat pointer).
 *  - Tanpa malloc, tanpa float, memakai buffer statis kecil sesuai config.h.
 */
#ifndef LOGGER_H
#define LOGGER_H

#include <stdint.h>
#include "common_types.h"
#include "config.h"

#ifdef __cplusplus
extern "C" {
#endif

/* State internal logger (alokasi statis ~130 byte SRAM). */
typedef struct {
    LogRecord slots[LOG_RING_SLOTS];
    uint8_t   head;                /* indeks tulis berikutnya */
    uint8_t   tail;                /* indeks baca berikutnya */
    uint8_t   count;               /* jumlah record aktif dalam buffer */
    uint8_t   header_sent;         /* 1 jika header CSV sudah dikirim */
    uint32_t  total_written;       /* total record berhasil dikirim ke HAL */
    uint32_t  dropped_count;       /* total record tertimpa karena buffer penuh */
    uint32_t  line_overflow_count; /* total baris melebihi LOG_LINE_MAX */
} LoggerState;

/* Inisialisasi state logger sebelum loop utama dimulai. */
void logger_init(LoggerState *st);

/* Masukkan satu LogRecord ke ring buffer.
 * Jika buffer penuh, record terlama ditimpa dan *dropped diisi 1 (0 jika aman). */
void logger_push(LoggerState *st, const LogRecord *rec, uint8_t *dropped);

/* Kirim semua record yang mengantre di ring buffer melalui hal_log_write().
 * Otomatis mengirim LOG_CSV_HEADER pada pemanggilan pertama.
 * *flushed_count diisi jumlah record yang berhasil ditulis pada siklus ini. */
void logger_flush(LoggerState *st, uint8_t *flushed_count);

/* Gabungan push + flush langsung (praktis untuk siklus utama 1 Hz). */
void logger_log_now(LoggerState *st, const LogRecord *rec, uint8_t *dropped);

/* Kirim baris diagnostik sistem berawalan '#' (mis. peringatan SRAM rendah). */
void logger_write_diag(const char *tag, int32_t value);

/* Ambil statistik logging untuk evaluasi kinerja dan pengujian memori. */
void logger_get_stats(const LoggerState *st,
                      uint32_t *written,
                      uint32_t *dropped,
                      uint8_t *pending);

#ifdef __cplusplus
}
#endif

#endif /* LOGGER_H */