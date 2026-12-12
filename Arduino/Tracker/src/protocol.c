/*
 * protocol.c - Implementasi serialisasi dan parsing CSV tanpa float/snprintf.
 */
#include "protocol.h"
#include <string.h>

/* ---- Helper internal (semua bertipe void sesuai aturan tugas) ----- */

static void buf_put_char(char *buf,
                         uint16_t cap,
                         uint16_t *idx,
                         uint8_t *overflow,
                         char c) {
    if (cap == 0u) {
        *overflow = 1u;
        return;
    }
    if (*idx < (uint16_t)(cap - 1u)) {
        buf[*idx] = c;
        (*idx)++;
    } else {
        *overflow = 1u;
    }
}

static void buf_put_str(char *buf,
                        uint16_t cap,
                        uint16_t *idx,
                        uint8_t *overflow,
                        const char *s) {
    if (s == NULL) {
        return;
    }
    while (*s != '\0') {
        buf_put_char(buf, cap, idx, overflow, *s);
        s++;
    }
}

static void buf_put_u32(char *buf,
                        uint16_t cap,
                        uint16_t *idx,
                        uint8_t *overflow,
                        uint32_t val) {
    char tmp[12];
    uint8_t n = 0u;

    if (val == 0u) {
        buf_put_char(buf, cap, idx, overflow, '0');
        return;
    }

    while (val > 0u && n < (uint8_t)sizeof(tmp)) {
        tmp[n] = (char)('0' + (val % 10u));
        n++;
        val /= 10u;
    }

    while (n > 0u) {
        n--;
        buf_put_char(buf, cap, idx, overflow, tmp[n]);
    }
}

static void buf_put_i32(char *buf,
                        uint16_t cap,
                        uint16_t *idx,
                        uint8_t *overflow,
                        int32_t val) {
    uint32_t mag;

    if (val < 0) {
        buf_put_char(buf, cap, idx, overflow, '-');
        /* Hindari signed overflow untuk INT32_MIN */
        mag = (uint32_t)(-(val + 1)) + 1u;
    } else {
        mag = (uint32_t)val;
    }

    buf_put_u32(buf, cap, idx, overflow, mag);
}

static void parse_next_i32(const char **cursor, int32_t *out_val, uint8_t *ok) {
    const char *p;
    int32_t sign = 1;
    uint32_t acc = 0u;
    uint8_t digits = 0u;

    *ok = 0u;
    *out_val = 0;

    if (cursor == NULL || *cursor == NULL) {
        return;
    }
    p = *cursor;

    while (*p == ' ' || *p == '\t') {
        p++;
    }

    if (*p == '-') {
        sign = -1;
        p++;
    } else if (*p == '+') {
        p++;
    }

    while (*p >= '0' && *p <= '9') {
        uint32_t d = (uint32_t)(*p - '0');
        if (acc > 214748364u || (acc == 214748364u && d > 8u)) {
            return; /* overflow */
        }
        acc = acc * 10u + d;
        digits++;
        p++;
    }

    while (*p == ' ' || *p == '\t') {
        p++;
    }

    if (digits == 0u) {
        return;
    }

    if (sign > 0 && acc > 2147483647u) {
        return;
    }

    if (sign < 0) {
        if (acc == 2147483648u) {
            *out_val = (-2147483647L - 1L);
        } else {
            *out_val = -(int32_t)acc;
        }
    } else {
        *out_val = (int32_t)acc;
    }

    *cursor = p;
    *ok = 1u;
}

static void parse_next_u32(const char **cursor, uint32_t *out_val, uint8_t *ok) {
    const char *p;
    uint32_t acc = 0u;
    uint8_t digits = 0u;

    *ok = 0u;
    *out_val = 0u;

    if (cursor == NULL || *cursor == NULL) {
        return;
    }
    p = *cursor;

    while (*p == ' ' || *p == '\t') {
        p++;
    }

    while (*p >= '0' && *p <= '9') {
        uint32_t d = (uint32_t)(*p - '0');
        if (acc > 429496729u || (acc == 429496729u && d > 5u)) {
            return; /* overflow */
        }
        acc = acc * 10u + d;
        digits++;
        p++;
    }

    while (*p == ' ' || *p == '\t') {
        p++;
    }

    if (digits == 0u) {
        return;
    }

    *out_val = acc;
    *cursor = p;
    *ok = 1u;
}

static void expect_comma(const char **cursor, uint8_t *ok) {
    if (*cursor != NULL && **cursor == ',') {
        (*cursor)++;
        *ok = 1u;
    } else {
        *ok = 0u;
    }
}

/* ---- API Publik --------------------------------------------------- */

void proto_format_header(char *buf, uint16_t cap, uint16_t *out_len) {
    uint16_t idx = 0u;
    uint8_t overflow = 0u;

    if (buf == NULL || cap == 0u) {
        if (out_len != NULL) {
            *out_len = 0u;
        }
        return;
    }

    buf_put_str(buf, cap, &idx, &overflow, LOG_CSV_HEADER);
    buf_put_str(buf, cap, &idx, &overflow, "\r\n");
    buf[idx] = '\0';

    if (out_len != NULL) {
        *out_len = idx;
    }
}

void proto_format_record(const LogRecord *rec,
                         char *buf,
                         uint16_t cap,
                         uint16_t *out_len,
                         uint8_t *overflow) {
    uint16_t idx = 0u;
    uint8_t ovf = 0u;

    if (buf == NULL || cap == 0u || rec == NULL) {
        if (out_len != NULL) {
            *out_len = 0u;
        }
        if (overflow != NULL) {
            *overflow = 1u;
        }
        return;
    }

    /* Urutan wajib cocok dengan LOG_CSV_HEADER di config.h:
     * t,lat_raw,lon_raw,lat_filt,lon_filt,fix,sats,hdop,state,dist_edge,warning,emergency */
    buf_put_u32(buf, cap, &idx, &ovf, rec->t_sec);
    buf_put_char(buf, cap, &idx, &ovf, ',');
    buf_put_i32(buf, cap, &idx, &ovf, rec->lat_raw_e6);
    buf_put_char(buf, cap, &idx, &ovf, ',');
    buf_put_i32(buf, cap, &idx, &ovf, rec->lon_raw_e6);
    buf_put_char(buf, cap, &idx, &ovf, ',');
    buf_put_i32(buf, cap, &idx, &ovf, rec->lat_filt_e6);
    buf_put_char(buf, cap, &idx, &ovf, ',');
    buf_put_i32(buf, cap, &idx, &ovf, rec->lon_filt_e6);
    buf_put_char(buf, cap, &idx, &ovf, ',');
    buf_put_u32(buf, cap, &idx, &ovf, (uint32_t)rec->fix);
    buf_put_char(buf, cap, &idx, &ovf, ',');
    buf_put_u32(buf, cap, &idx, &ovf, (uint32_t)rec->sats);
    buf_put_char(buf, cap, &idx, &ovf, ',');
    buf_put_u32(buf, cap, &idx, &ovf, (uint32_t)rec->hdop_x10);
    buf_put_char(buf, cap, &idx, &ovf, ',');
    buf_put_u32(buf, cap, &idx, &ovf, (uint32_t)rec->state);
    buf_put_char(buf, cap, &idx, &ovf, ',');
    buf_put_i32(buf, cap, &idx, &ovf, (int32_t)rec->dist_edge_m);
    buf_put_char(buf, cap, &idx, &ovf, ',');
    buf_put_u32(buf, cap, &idx, &ovf, (uint32_t)rec->warning);
    buf_put_char(buf, cap, &idx, &ovf, ',');
    buf_put_u32(buf, cap, &idx, &ovf, (uint32_t)rec->emergency);
    buf_put_str(buf, cap, &idx, &ovf, "\r\n");

    buf[idx] = '\0';

    if (out_len != NULL) {
        *out_len = idx;
    }
    if (overflow != NULL) {
        *overflow = ovf;
    }
}

void proto_format_diag(const char *tag,
                       int32_t value,
                       char *buf,
                       uint16_t cap,
                       uint16_t *out_len) {
    uint16_t idx = 0u;
    uint8_t ovf = 0u;

    if (buf == NULL || cap == 0u) {
        if (out_len != NULL) {
            *out_len = 0u;
        }
        return;
    }

    buf_put_char(buf, cap, &idx, &ovf, '#');
    buf_put_str(buf, cap, &idx, &ovf, (tag != NULL) ? tag : "DIAG");
    buf_put_char(buf, cap, &idx, &ovf, ',');
    buf_put_i32(buf, cap, &idx, &ovf, value);
    buf_put_str(buf, cap, &idx, &ovf, "\r\n");
    buf[idx] = '\0';

    if (out_len != NULL) {
        *out_len = idx;
    }
}

void proto_parse_csv_line(const char *line,
                          LogRecord *out,
                          ProtoParseStatus *status) {
    const char *p = line;
    LogRecord tmp;
    uint32_t uval = 0u;
    int32_t ival = 0;
    uint8_t ok = 0u;

    if (status == NULL) {
        return;
    }
    if (line == NULL || out == NULL) {
        *status = PROTO_PARSE_ERR_VALUE;
        return;
    }

    memset(&tmp, 0, sizeof(tmp));

    while (*p == ' ' || *p == '\t') {
        p++;
    }

    if (*p == '\0' || *p == '\r' || *p == '\n') {
        *status = PROTO_PARSE_EMPTY;
        return;
    }

    if (*p == '#') {
        *status = PROTO_PARSE_COMMENT;
        return;
    }

    /* Cek apakah baris adalah header CSV */
    if (strncmp(p, "t,lat_raw", 9) == 0) {
        *status = PROTO_PARSE_HEADER;
        return;
    }

    /* 1. t */
    parse_next_u32(&p, &uval, &ok);
    if (!ok) { *status = PROTO_PARSE_ERR_VALUE; return; }
    tmp.t_sec = uval;
    expect_comma(&p, &ok);
    if (!ok) { *status = PROTO_PARSE_ERR_COLS; return; }

    /* 2. lat_raw */
    parse_next_i32(&p, &ival, &ok);
    if (!ok) { *status = PROTO_PARSE_ERR_VALUE; return; }
    tmp.lat_raw_e6 = ival;
    expect_comma(&p, &ok);
    if (!ok) { *status = PROTO_PARSE_ERR_COLS; return; }

    /* 3. lon_raw */
    parse_next_i32(&p, &ival, &ok);
    if (!ok) { *status = PROTO_PARSE_ERR_VALUE; return; }
    tmp.lon_raw_e6 = ival;
    expect_comma(&p, &ok);
    if (!ok) { *status = PROTO_PARSE_ERR_COLS; return; }

    /* 4. lat_filt */
    parse_next_i32(&p, &ival, &ok);
    if (!ok) { *status = PROTO_PARSE_ERR_VALUE; return; }
    tmp.lat_filt_e6 = ival;
    expect_comma(&p, &ok);
    if (!ok) { *status = PROTO_PARSE_ERR_COLS; return; }

    /* 5. lon_filt */
    parse_next_i32(&p, &ival, &ok);
    if (!ok) { *status = PROTO_PARSE_ERR_VALUE; return; }
    tmp.lon_filt_e6 = ival;
    expect_comma(&p, &ok);
    if (!ok) { *status = PROTO_PARSE_ERR_COLS; return; }

    /* 6. fix */
    parse_next_u32(&p, &uval, &ok);
    if (!ok || uval > 255u) { *status = PROTO_PARSE_ERR_VALUE; return; }
    tmp.fix = (uint8_t)uval;
    expect_comma(&p, &ok);
    if (!ok) { *status = PROTO_PARSE_ERR_COLS; return; }

    /* 7. sats */
    parse_next_u32(&p, &uval, &ok);
    if (!ok || uval > 255u) { *status = PROTO_PARSE_ERR_VALUE; return; }
    tmp.sats = (uint8_t)uval;
    expect_comma(&p, &ok);
    if (!ok) { *status = PROTO_PARSE_ERR_COLS; return; }

    /* 8. hdop */
    parse_next_u32(&p, &uval, &ok);
    if (!ok || uval > 255u) { *status = PROTO_PARSE_ERR_VALUE; return; }
    tmp.hdop_x10 = (uint8_t)uval;
    expect_comma(&p, &ok);
    if (!ok) { *status = PROTO_PARSE_ERR_COLS; return; }

    /* 9. state */
    parse_next_u32(&p, &uval, &ok);
    if (!ok || uval > (uint32_t)TS_OUTSIDE_CONFIRMED) {
        *status = PROTO_PARSE_ERR_VALUE;
        return;
    }
    tmp.state = (uint8_t)uval;
    expect_comma(&p, &ok);
    if (!ok) { *status = PROTO_PARSE_ERR_COLS; return; }

    /* 10. dist_edge */
    parse_next_i32(&p, &ival, &ok);
    if (!ok || ival < -32768L || ival > 32767L) {
        *status = PROTO_PARSE_ERR_VALUE;
        return;
    }
    tmp.dist_edge_m = (int16_t)ival;
    expect_comma(&p, &ok);
    if (!ok) { *status = PROTO_PARSE_ERR_COLS; return; }

    /* 11. warning */
    parse_next_u32(&p, &uval, &ok);
    if (!ok || uval > 1u) { *status = PROTO_PARSE_ERR_VALUE; return; }
    tmp.warning = (uint8_t)uval;
    expect_comma(&p, &ok);
    if (!ok) { *status = PROTO_PARSE_ERR_COLS; return; }

    /* 12. emergency */
    parse_next_u32(&p, &uval, &ok);
    if (!ok || uval > 1u) { *status = PROTO_PARSE_ERR_VALUE; return; }
    tmp.emergency = (uint8_t)uval;

    /* Pastikan tidak ada kolom berlebih atau sampah karakter di ujung baris */
    if (*p != '\0' && *p != '\r' && *p != '\n') {
        *status = PROTO_PARSE_ERR_COLS;
        return;
    }

    *out = tmp;
    *status = PROTO_PARSE_OK;
}