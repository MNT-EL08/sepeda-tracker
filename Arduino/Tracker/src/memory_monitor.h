/*
 * memory_monitor.h - Pemantauan sisa SRAM runtime dan peringatan memori rendah.
 *
 * Aturan tugas:
 *  - Semua fungsi bertipe void (hasil dikembalikan lewat pointer).
 *  - Tanpa malloc, tanpa float, portabel antara Arduino AVR dan PC.
 */
#ifndef MEMORY_MONITOR_H
#define MEMORY_MONITOR_H

#include <stdint.h>
#include "config.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Statistik pemakaian SRAM selama runtime (alokasi statis 10 byte). */
typedef struct {
    uint16_t initial_free_bytes; /* free RAM tepat setelah inisialisasi */
    uint16_t last_free_bytes;    /* pembacaan free RAM terakhir */
    uint16_t min_free_bytes;     /* free RAM terendah yang pernah tercapai */
    uint16_t low_warn_count;     /* jumlah kejadian free RAM < MEM_FREE_MIN_BYTES */
    uint8_t  warned_active;      /* 1 jika peringatan aktif (mencegah spam log) */
    uint8_t  reserved;           /* padding alignment */
} MemStats;

/* Inisialisasi monitor memori, catat free RAM awal, dan kirim #MEM_INIT ke log. */
void mem_mon_init(MemStats *st);

/* Sampel free RAM saat ini.
 * *is_low diisi 1 jika free RAM < MEM_FREE_MIN_BYTES, atau 0 jika aman.
 * Mengirim baris diagnostik #LOW_RAM saat pertama kali melewati ambang batas
 * atau saat mencetak rekor terendah baru. */
void mem_mon_sample(MemStats *st, uint8_t *is_low);

/* Kirim ringkasan statistik memori (#MEM_MIN dan #MEM_LAST) ke log serial
 * untuk kebutuhan pencatatan data pengujian. */
void mem_mon_report_summary(const MemStats *st);

#ifdef __cplusplus
}
#endif

#endif /* MEMORY_MONITOR_H */