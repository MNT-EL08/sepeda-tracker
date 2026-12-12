/*
 * logger.c - Implementasi ring buffer logger dan streaming serial via HAL.
 */
#include "logger.h"
#include "protocol.h"
#include "hal.h"
#include <string.h>

void logger_init(LoggerState *st) {
    if (st == NULL) {
        return;
    }
    memset(st, 0, sizeof(*st));
}

void logger_push(LoggerState *st, const LogRecord *rec, uint8_t *dropped) {
    uint8_t was_dropped = 0u;

    if (st == NULL || rec == NULL) {
        if (dropped != NULL) {
            *dropped = 1u;
        }
        return;
    }

    /* Jika ring buffer penuh, geser tail (timpa slot terlama) agar posisi
     * terbaru dan status emergency tidak hilang. */
    if (st->count >= (uint8_t)LOG_RING_SLOTS) {
        st->tail = (uint8_t)((st->tail + 1u) % (uint8_t)LOG_RING_SLOTS);
        st->count--;
        st->dropped_count++;
        was_dropped = 1u;
    }

    st->slots[st->head] = *rec;
    st->head = (uint8_t)((st->head + 1u) % (uint8_t)LOG_RING_SLOTS);
    st->count++;

    if (dropped != NULL) {
        *dropped = was_dropped;
    }
}

void logger_flush(LoggerState *st, uint8_t *flushed_count) {
    char line[LOG_LINE_MAX];
    uint16_t len = 0u;
    uint8_t overflow = 0u;
    uint8_t sent = 0u;

    if (st == NULL) {
        if (flushed_count != NULL) {
            *flushed_count = 0u;
        }
        return;
    }

    /* Kirim header CSV sekali di awal sesi log */
    if (!st->header_sent) {
        proto_format_header(line, (uint16_t)sizeof(line), &len);
        if (len > 0u) {
            hal_log_write(line, len);
        }
        st->header_sent = 1u;
    }

    while (st->count > 0u) {
        const LogRecord *rec = &st->slots[st->tail];

        proto_format_record(rec,
                            line,
                            (uint16_t)sizeof(line),
                            &len,
                            &overflow);
        if (overflow != 0u) {
            st->line_overflow_count++;
        }

        if (len > 0u) {
            hal_log_write(line, len);
        }

        st->tail = (uint8_t)((st->tail + 1u) % (uint8_t)LOG_RING_SLOTS);
        st->count--;
        st->total_written++;
        sent++;
    }

    if (flushed_count != NULL) {
        *flushed_count = sent;
    }
}

void logger_log_now(LoggerState *st, const LogRecord *rec, uint8_t *dropped) {
    uint8_t flushed = 0u;

    logger_push(st, rec, dropped);
    logger_flush(st, &flushed);
}

void logger_write_diag(const char *tag, int32_t value) {
    char line[LOG_LINE_MAX];
    uint16_t len = 0u;

    proto_format_diag(tag, value, line, (uint16_t)sizeof(line), &len);
    if (len > 0u) {
        hal_log_write(line, len);
    }
}

void logger_get_stats(const LoggerState *st,
                      uint32_t *written,
                      uint32_t *dropped,
                      uint8_t *pending) {
    if (st == NULL) {
        if (written != NULL) { *written = 0u; }
        if (dropped != NULL) { *dropped = 0u; }
        if (pending != NULL) { *pending = 0u; }
        return;
    }

    if (written != NULL) { *written = st->total_written; }
    if (dropped != NULL) { *dropped = st->dropped_count; }
    if (pending != NULL) { *pending = st->count; }
}