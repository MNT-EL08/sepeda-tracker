/*
 * memory_monitor.c - Implementasi pemantau sisa SRAM runtime via HAL.
 */
#include "memory_monitor.h"
#include "hal.h"
#include "logger.h"
#include <string.h>

void mem_mon_init(MemStats *st) {
    uint16_t free_now = 0u;

    if (st == NULL) {
        return;
    }

    memset(st, 0, sizeof(*st));
    hal_free_ram(&free_now);

    st->initial_free_bytes = free_now;
    st->last_free_bytes    = free_now;
    st->min_free_bytes     = free_now;

    /* Catat baseline free RAM di awal sesi log (0xFFFF menandakan mode PC) */
    logger_write_diag("MEM_INIT", (int32_t)free_now);

    if (free_now < (uint16_t)MEM_FREE_MIN_BYTES) {
        st->low_warn_count = 1u;
        st->warned_active  = 1u;
        logger_write_diag("LOW_RAM", (int32_t)free_now);
    }
}

void mem_mon_sample(MemStats *st, uint8_t *is_low) {
    uint16_t free_now = 0u;
    uint8_t prev_min_beaten = 0u;

    if (is_low != NULL) {
        *is_low = 0u;
    }
    if (st == NULL) {
        return;
    }

    hal_free_ram(&free_now);
    st->last_free_bytes = free_now;

    if (free_now < st->min_free_bytes) {
        st->min_free_bytes = free_now;
        prev_min_beaten = 1u;
    }

    if (free_now < (uint16_t)MEM_FREE_MIN_BYTES) {
        st->low_warn_count++;
        if (is_low != NULL) {
            *is_low = 1u;
        }

        /* Kirim peringatan saat pertama kali turun di bawah ambang atau
         * jika sisa RAM kembali menyusut ke titik terendah baru. */
        if (!st->warned_active || prev_min_beaten) {
            logger_write_diag("LOW_RAM", (int32_t)free_now);
            st->warned_active = 1u;
        }
    } else {
        st->warned_active = 0u;
    }
}

void mem_mon_report_summary(const MemStats *st) {
    if (st == NULL) {
        return;
    }

    logger_write_diag("MEM_MIN", (int32_t)st->min_free_bytes);
    logger_write_diag("MEM_LAST", (int32_t)st->last_free_bytes);
}