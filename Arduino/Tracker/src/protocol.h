/*
 * protocol.h - Serialisasi dan parsing record CSV log serta pesan protokol.
 *
 * Aturan tugas:
 *  - Semua fungsi bertipe void (hasil dikembalikan lewat pointer).
 *  - Tanpa malloc, tanpa float, portabel antara Arduino AVR dan PC.
 */
#ifndef PROTOCOL_H
#define PROTOCOL_H

#include <stdint.h>
#include "common_types.h"
#include "config.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Status hasil parsing satu baris CSV log (dipakai di PC / uji replay). */
typedef enum {
    PROTO_PARSE_OK = 0,       /* baris valid dan terisi ke LogRecord */
    PROTO_PARSE_COMMENT,      /* baris diawali '#' (info/peringatan sistem) */
    PROTO_PARSE_EMPTY,        /* baris kosong atau hanya spasi/newline */
    PROTO_PARSE_HEADER,       /* baris header CSV (LOG_CSV_HEADER) */
    PROTO_PARSE_ERR_COLS,     /* jumlah kolom tidak tepat (harus 12 kolom) */
    PROTO_PARSE_ERR_VALUE     /* nilai angka tidak valid atau di luar rentang */
} ProtoParseStatus;

/* Tulis header CSV (LOG_CSV_HEADER + "\r\n") ke buf.
 * *out_len diisi jumlah byte tertulis (tanpa '\0'). */
void proto_format_header(char *buf, uint16_t cap, uint16_t *out_len);

/* Serialisasi satu LogRecord menjadi baris CSV sesuai urutan LOG_CSV_HEADER:
 * t,lat_raw,lon_raw,lat_filt,lon_filt,fix,sats,hdop,state,dist_edge,warning,emergency\r\n
 * *out_len  : panjang string hasil (tanpa '\0').
 * *overflow : 1 jika kapasitas buf tidak cukup (baris terpotong), 0 jika aman. */
void proto_format_record(const LogRecord *rec,
                         char *buf,
                         uint16_t cap,
                         uint16_t *out_len,
                         uint8_t *overflow);

/* Format pesan diagnostik/peringatan sistem berawalan '#' agar mudah
 * dibedakan dari baris data CSV oleh pembaca di PC.
 * Contoh keluaran: "#WARN,code=1,val=240\r\n" */
void proto_format_diag(const char *tag,
                       int32_t value,
                       char *buf,
                       uint16_t cap,
                       uint16_t *out_len);

/* Parsing satu baris teks CSV menjadi LogRecord (toleran terhadap baris rusak).
 * Digunakan oleh program analisis PC (pc/log_reader.c) maupun unit test. */
void proto_parse_csv_line(const char *line,
                          LogRecord *out,
                          ProtoParseStatus *status);

#ifdef __cplusplus
}
#endif

#endif /* PROTOCOL_H */