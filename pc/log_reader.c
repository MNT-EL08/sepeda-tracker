/*
 * log_reader.c - Implementasi pembaca log CSV toleran error di sisi PC.
 */
#include "log_reader.h"
#include "protocol.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define READER_LINE_BUF_LEN 512u
#define READER_INIT_CAP     256u

/* ---- Helper Internal (semua bertipe void sesuai aturan tugas) ----- */

static void dataset_append_record(LogDataset *ds,
                                  const LogRecord *rec,
                                  uint8_t *ok) {
    if (ok != NULL) {
        *ok = 0u;
    }
    if (ds == NULL || rec == NULL) {
        return;
    }

    if (ds->count >= ds->capacity) {
        uint32_t new_cap = (ds->capacity == 0u)
                           ? READER_INIT_CAP
                           : (ds->capacity * 2u);
        LogRecord *grown = (LogRecord *)realloc(ds->records,
                                                (size_t)new_cap * sizeof(LogRecord));
        if (grown == NULL) {
            return;
        }
        ds->records  = grown;
        ds->capacity = new_cap;
    }

    ds->records[ds->count] = *rec;
    ds->count++;

    if (ok != NULL) {
        *ok = 1u;
    }
}

static void parse_diag_comment(const char *line, LogDataset *ds) {
    const char *p = line;
    long val = 0L;
    char *endptr = NULL;

    if (p == NULL || ds == NULL) {
        return;
    }

    while (*p == ' ' || *p == '\t') {
        p++;
    }
    if (*p != '#') {
        return;
    }
    p++; /* lewati '#' */

    if (strncmp(p, "MEM_INIT,", 9) == 0) {
        val = strtol(p + 9, &endptr, 10);
        if (endptr != (p + 9)) {
            ds->mem_init_bytes = (int32_t)val;
        }
    } else if (strncmp(p, "MEM_MIN,", 8) == 0) {
        val = strtol(p + 8, &endptr, 10);
        if (endptr != (p + 8)) {
            ds->mem_min_bytes = (int32_t)val;
        }
    } else if (strncmp(p, "MEM_LAST,", 9) == 0) {
        val = strtol(p + 9, &endptr, 10);
        if (endptr != (p + 9)) {
            ds->mem_last_bytes = (int32_t)val;
        }
    } else if (strncmp(p, "LOW_RAM,", 8) == 0) {
        ds->low_ram_events++;
    }
}

static void drain_rest_of_line(FILE *fp) {
    int ch;
    if (fp == NULL) {
        return;
    }
    do {
        ch = fgetc(fp);
    } while (ch != EOF && ch != '\n');
}

/* ---- API Publik --------------------------------------------------- */

void log_dataset_init(LogDataset *ds) {
    if (ds == NULL) {
        return;
    }
    memset(ds, 0, sizeof(*ds));
    ds->mem_init_bytes = -1;
    ds->mem_min_bytes  = -1;
    ds->mem_last_bytes = -1;
}

void log_dataset_free(LogDataset *ds) {
    if (ds == NULL) {
        return;
    }
    if (ds->records != NULL) {
        free(ds->records);
        ds->records = NULL;
    }
    ds->count    = 0u;
    ds->capacity = 0u;
}

void log_reader_load_file(const char *path, LogDataset *ds, uint8_t *ok) {
    FILE *fp = NULL;
    char buf[READER_LINE_BUF_LEN];

    if (ok != NULL) {
        *ok = 0u;
    }
    if (path == NULL || ds == NULL) {
        return;
    }

    log_dataset_free(ds);
    log_dataset_init(ds);

    fp = fopen(path, "rb");
    if (fp == NULL) {
        return;
    }

    while (fgets(buf, (int)sizeof(buf), fp) != NULL) {
        size_t len = strlen(buf);
        LogRecord rec;
        ProtoParseStatus st = PROTO_PARSE_EMPTY;

        ds->total_lines++;

        /* Deteksi baris yang terlalu panjang (tidak memuat '\n' sebelum EOF) */
        if (len == (sizeof(buf) - 1u) && buf[len - 1u] != '\n') {
            int next_ch = fgetc(fp);
            if (next_ch != EOF && next_ch != '\n') {
                ds->truncated_rows++;
                drain_rest_of_line(fp);
                continue;
            }
        }

        proto_parse_csv_line(buf, &rec, &st);

        switch (st) {
            case PROTO_PARSE_OK: {
                uint8_t appended = 0u;
                dataset_append_record(ds, &rec, &appended);
                if (appended != 0u) {
                    ds->valid_rows++;
                }
                break;
            }
            case PROTO_PARSE_COMMENT:
                ds->comment_rows++;
                parse_diag_comment(buf, ds);
                break;

            case PROTO_PARSE_HEADER:
                ds->header_rows++;
                break;

            case PROTO_PARSE_EMPTY:
                ds->empty_rows++;
                break;

            case PROTO_PARSE_ERR_COLS:
                ds->err_cols_rows++;
                break;

            case PROTO_PARSE_ERR_VALUE:
            default:
                ds->err_value_rows++;
                break;
        }
    }

    fclose(fp);

    if (ok != NULL) {
        *ok = 1u;
    }
}

void log_reader_print_summary(const LogDataset *ds) {
    uint32_t total_corrupt;

    if (ds == NULL) {
        return;
    }

    total_corrupt = ds->err_cols_rows + ds->err_value_rows + ds->truncated_rows;

    printf("=== Ringkasan Pembacaan Log CSV ===\n");
    printf("Total baris dibaca  : %lu\n", (unsigned long)ds->total_lines);
    printf("Record valid        : %lu\n", (unsigned long)ds->valid_rows);
    printf("Baris header/kosong : %lu / %lu\n",
           (unsigned long)ds->header_rows, (unsigned long)ds->empty_rows);
    printf("Baris komentar (#)  : %lu\n", (unsigned long)ds->comment_rows);
    printf("Baris rusak total   : %lu (kolom=%lu, nilai=%lu, terpotong=%lu)\n",
           (unsigned long)total_corrupt,
           (unsigned long)ds->err_cols_rows,
           (unsigned long)ds->err_value_rows,
           (unsigned long)ds->truncated_rows);

    if (ds->mem_init_bytes >= 0) {
        if (ds->mem_init_bytes == 0xFFFF) {
            printf("Mode eksekusi       : Simulasi PC (free RAM = 0xFFFF)\n");
        } else {
            printf("SRAM bebas (AVR)    : init=%ld B, min=%ld B, last=%ld B, low_ram_events=%lu\n",
                   (long)ds->mem_init_bytes,
                   (long)ds->mem_min_bytes,
                   (long)ds->mem_last_bytes,
                   (unsigned long)ds->low_ram_events);
        }
    }
}