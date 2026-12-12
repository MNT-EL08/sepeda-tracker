/*
 * log_reader.h - Pembaca file log CSV yang toleran terhadap baris rusak
 *                dan pengekstrak pesan diagnostik memori (#MEM_*, #LOW_RAM).
 *
 * Aturan tugas:
 *  - Semua fungsi bertipe void (hasil dikembalikan lewat pointer).
 */
#ifndef LOG_READER_H
#define LOG_READER_H

#include <stdint.h>
#include "common_types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Kumpulan record valid beserta ringkasan kualitas parsing dan diagnostik RAM */
typedef struct {
    LogRecord *records;
    uint32_t   count;
    uint32_t   capacity;

    /* Statistik baris file CSV */
    uint32_t   total_lines;
    uint32_t   valid_rows;
    uint32_t   comment_rows;
    uint32_t   header_rows;
    uint32_t   empty_rows;
    uint32_t   err_cols_rows;
    uint32_t   err_value_rows;
    uint32_t   truncated_rows;

    /* Diagnostik SRAM yang tertangkap dari baris '#' (-1 jika tidak ada) */
    int32_t    mem_init_bytes;
    int32_t    mem_min_bytes;
    int32_t    mem_last_bytes;
    uint32_t   low_ram_events;
} LogDataset;

/* Inisialisasi struktur LogDataset sebelum dipakai memuat file. */
void log_dataset_init(LogDataset *ds);

/* Bebaskan memori dinamis di dalam LogDataset. */
void log_dataset_free(LogDataset *ds);

/* Muat seluruh isi file CSV ke dalam LogDataset.
 * *ok diisi 1 jika file berhasil dibuka & dibaca, atau 0 jika gagal membuka file. */
void log_reader_load_file(const char *path, LogDataset *ds, uint8_t *ok);

/* Cetak ringkasan hasil pembacaan file (jumlah baris valid, rusak, & SRAM) ke stdout. */
void log_reader_print_summary(const LogDataset *ds);

#ifdef __cplusplus
}
#endif

#endif /* LOG_READER_H */