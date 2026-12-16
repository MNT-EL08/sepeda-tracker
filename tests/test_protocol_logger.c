/*
 * test_protocol_logger.c - Unit test modul D (protocol, logger, memory_monitor,
 *                          log_reader, dan stats) untuk dijalankan di PC.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

#include "common_types.h"
#include "config.h"
#include "hal.h"
#include "protocol.h"
#include "logger.h"
#include "memory_monitor.h"
#include "log_reader.h"
#include "stats.h"

static int pass_cnt = 0;
static int fail_cnt = 0;

static void check(int ok, const char *msg) {
    if (ok) {
        pass_cnt++;
    } else {
        fail_cnt++;
        printf("FAIL: %s\n", msg);
    }
}

/* ---- Mock HAL untuk menguji logger.c & memory_monitor.c di PC ---- */
static char     mock_log_buf[2048];
static uint16_t mock_log_len = 0u;
static uint16_t mock_free_ram = 1400u;

static void mock_log_clear(void) {
    memset(mock_log_buf, 0, sizeof(mock_log_buf));
    mock_log_len = 0u;
}

static void mock_hal_reset(void) {
    mock_log_clear();
    mock_free_ram = 1400u;
}

void hal_init(void) {}
void hal_uart_read_byte(uint8_t *byte, uint8_t *got) {
    if (byte != NULL) { *byte = 0u; }
    if (got != NULL) { *got = 0u; }
}
void hal_millis(uint32_t *ms) {
    if (ms != NULL) { *ms = 0u; }
}
void hal_log_write(const char *buf, uint16_t len) {
    uint16_t i;
    if (buf == NULL || len == 0u) {
        return;
    }
    for (i = 0u; i < len && mock_log_len < (uint16_t)(sizeof(mock_log_buf) - 1u); i++) {
        mock_log_buf[mock_log_len++] = buf[i];
    }
    mock_log_buf[mock_log_len] = '\0';
}
void hal_emergency_set(uint8_t level) { (void)level; }
void hal_warning_set(uint8_t level) { (void)level; }
void hal_free_ram(uint16_t *bytes) {
    if (bytes != NULL) {
        *bytes = mock_free_ram;
    }
}

/* ---- Pengujian protocol.c ---- */
static void test_protocol(void) {
    char buf[LOG_LINE_MAX];
    char small_buf[16];
    uint16_t len = 0u;
    uint8_t ovf = 0u;
    LogRecord rec, parsed;
    ProtoParseStatus st = PROTO_PARSE_EMPTY;

    proto_format_header(buf, (uint16_t)sizeof(buf), &len);
    check(len > 10u && strncmp(buf, LOG_CSV_HEADER, strlen(LOG_CSV_HEADER)) == 0,
          "proto_format_header cocok dengan LOG_CSV_HEADER");

    memset(&rec, 0, sizeof(rec));
    rec.t_sec = 36025UL;
    rec.lat_raw_e6 = -6892980L;
    rec.lon_raw_e6 = 107610820L;
    rec.lat_filt_e6 = -6892960L;
    rec.lon_filt_e6 = 107610810L;
    rec.fix = 1u;
    rec.sats = 8u;
    rec.hdop_x10 = 12u;
    rec.state = (uint8_t)TS_OUTSIDE_CONFIRMED;
    rec.dist_edge_m = -15;
    rec.warning = 1u;
    rec.emergency = 0u;

    proto_format_record(&rec, buf, (uint16_t)sizeof(buf), &len, &ovf);
    check(ovf == 0u && len > 0u, "proto_format_record tidak overflow");

    proto_parse_csv_line(buf, &parsed, &st);
    check(st == PROTO_PARSE_OK, "round-trip proto_parse_csv_line OK");
    check(parsed.t_sec == rec.t_sec &&
          parsed.lat_raw_e6 == rec.lat_raw_e6 &&
          parsed.lon_raw_e6 == rec.lon_raw_e6 &&
          parsed.lat_filt_e6 == rec.lat_filt_e6 &&
          parsed.lon_filt_e6 == rec.lon_filt_e6 &&
          parsed.dist_edge_m == rec.dist_edge_m &&
          parsed.state == rec.state &&
          parsed.warning == rec.warning &&
          parsed.emergency == rec.emergency,
          "round-trip semua field LogRecord identik");

    proto_format_record(&rec, small_buf, (uint16_t)sizeof(small_buf), &len, &ovf);
    check(ovf == 1u, "deteksi overflow pada buffer kecil");

    proto_format_diag("MEM_INIT", 1420L, buf, (uint16_t)sizeof(buf), &len);
    check(strcmp(buf, "#MEM_INIT,1420\r\n") == 0, "proto_format_diag MEM_INIT");

    proto_parse_csv_line("", &parsed, &st);
    check(st == PROTO_PARSE_EMPTY, "baris kosong -> PROTO_PARSE_EMPTY");

    proto_parse_csv_line("#MEM_MIN,1396", &parsed, &st);
    check(st == PROTO_PARSE_COMMENT, "baris # -> PROTO_PARSE_COMMENT");

    proto_parse_csv_line(LOG_CSV_HEADER, &parsed, &st);
    check(st == PROTO_PARSE_HEADER, "baris header -> PROTO_PARSE_HEADER");

    proto_parse_csv_line("1,-6891500,107610700,CORRUPT", &parsed, &st);
    check(st == PROTO_PARSE_ERR_COLS || st == PROTO_PARSE_ERR_VALUE,
          "baris terpotong ditolak parser");

    proto_parse_csv_line("1,-6891500,107610700,-6891500,107610700,1,8,12,2,10,0,0,99",
                         &parsed, &st);
    check(st == PROTO_PARSE_ERR_COLS, "kolom berlebih -> PROTO_PARSE_ERR_COLS");

    proto_parse_csv_line("1,-6891500,107610700,-6891500,107610700,1,8,12,99,10,0,0",
                         &parsed, &st);
    check(st == PROTO_PARSE_ERR_VALUE, "state di luar rentang -> PROTO_PARSE_ERR_VALUE");
}

/* ---- Pengujian logger.c ---- */
static void test_logger(void) {
    LoggerState st;
    LogRecord rec;
    uint8_t dropped = 0u;
    uint8_t flushed = 0u;
    uint32_t written = 0u, drop_cnt = 0u;
    uint8_t pending = 0u;
    uint8_t i;

    mock_hal_reset();
    logger_init(&st);

    memset(&rec, 0, sizeof(rec));
    rec.lat_raw_e6 = -6891500L;
    rec.lon_raw_e6 = 107610700L;
    rec.lat_filt_e6 = -6891500L;
    rec.lon_filt_e6 = 107610700L;
    rec.fix = 1u;
    rec.sats = 8u;
    rec.hdop_x10 = 12u;
    rec.state = (uint8_t)TS_TRACKING_INSIDE;

    /* Dorong LOG_RING_SLOTS + 2 record tanpa flush -> harus menimpa 2 tertua */
    for (i = 0u; i < (uint8_t)(LOG_RING_SLOTS + 2u); i++) {
        rec.t_sec = (uint32_t)(100u + i);
        logger_push(&st, &rec, &dropped);
        if (i < (uint8_t)LOG_RING_SLOTS) {
            check(dropped == 0u, "logger_push belum penuh");
        } else {
            check(dropped == 1u, "logger_push penuh -> timpa record terlama");
        }
    }

    logger_get_stats(&st, &written, &drop_cnt, &pending);
    check(written == 0u && drop_cnt == 2u && pending == (uint8_t)LOG_RING_SLOTS,
          "statistik ring buffer sebelum flush");

    logger_flush(&st, &flushed);
    check(flushed == (uint8_t)LOG_RING_SLOTS, "logger_flush mengirim semua slot");
    check(strncmp(mock_log_buf, LOG_CSV_HEADER, strlen(LOG_CSV_HEADER)) == 0,
          "logger_flush mengirim header CSV di awal");
    check(strstr(mock_log_buf, "\n102,") != NULL && strstr(mock_log_buf, "\n100,") == NULL,
          "record tertua (t=100) tertimpa oleh terbaru (t=102..)");

    rec.t_sec = 200u;
    logger_log_now(&st, &rec, &dropped);
    logger_get_stats(&st, &written, &drop_cnt, &pending);
    check(dropped == 0u && written == (uint32_t)(LOG_RING_SLOTS + 1u) && pending == 0u,
          "logger_log_now menulis langsung");
}

/* ---- Pengujian memory_monitor.c ---- */
static void test_memory_monitor(void) {
    MemStats st;
    uint8_t is_low = 0u;

    mock_hal_reset();
    mock_free_ram = 1200u;
    mem_mon_init(&st);
    check(st.initial_free_bytes == 1200u && st.min_free_bytes == 1200u, "mem_mon_init baseline");
    check(strstr(mock_log_buf, "#MEM_INIT,1200") != NULL, "kirim #MEM_INIT");

    /* Turun di bawah MEM_FREE_MIN_BYTES (300) */
    mock_log_clear();
    mock_free_ram = 250u;
    mem_mon_sample(&st, &is_low);
    check(is_low == 1u && st.low_warn_count == 1u, "deteksi LOW_RAM pertama");
    check(strstr(mock_log_buf, "#LOW_RAM,250") != NULL, "kirim #LOW_RAM,250");

    /* Nilai sama (250) tidak boleh spam #LOW_RAM */
    mock_log_clear();
    mem_mon_sample(&st, &is_low);
    check(is_low == 1u && mock_log_len == 0u, "anti-spam LOW_RAM saat nilai sama");

    /* Rekor baru lebih rendah (200) -> harus lapor lagi */
    mock_log_clear();
    mock_free_ram = 200u;
    mem_mon_sample(&st, &is_low);
    check(st.min_free_bytes == 200u && strstr(mock_log_buf, "#LOW_RAM,200") != NULL,
          "kirim #LOW_RAM saat cetak rekor minimum baru");

    mock_log_clear();
    mem_mon_report_summary(&st);
    check(strstr(mock_log_buf, "#MEM_MIN,200") != NULL &&
          strstr(mock_log_buf, "#MEM_LAST,200") != NULL,
          "mem_mon_report_summary cetak MEM_MIN dan MEM_LAST");
}

/* ---- Pengujian log_reader.c & stats.c ---- */
static void test_reader_and_stats(void) {
    const char *tmp_path = "tmp_test_d.csv";
    FILE *fp = fopen(tmp_path, "wb");
    LogDataset ds;
    LogStatsSummary sum;
    uint8_t ok = 0u;
    int i;

    check(fp != NULL, "buat file uji log sementara");
    if (fp == NULL) {
        return;
    }

    fprintf(fp, "#MEM_INIT,1420\r\n");
    fprintf(fp, "%s\r\n", LOG_CSV_HEADER);
    fprintf(fp, "\r\n");
    fprintf(fp, "10,-6891500,107610700,-6891500,107610700,1,8,12,2,160,0,0\r\n");
    fprintf(fp, "11,-6891500\r\n");
    fprintf(fp, "11,-6891500,107610700,BARIS_RUSAK\r\n");
    fprintf(fp, "12,-6892980,107610700,-6892970,107610700,1,8,12,5,-3,1,0\r\n");
    fprintf(fp, "13,-6893200,107610700,-6893180,107610700,1,8,12,5,-26,1,1\r\n");
    for (i = 0; i < 600; i++) {
        fputc('X', fp);
    }
    fprintf(fp, "\r\n");
    fprintf(fp, "#LOW_RAM,280\r\n");
    fprintf(fp, "#MEM_MIN,280\r\n");
    fprintf(fp, "#MEM_LAST,1100\r\n");
    fclose(fp);

    log_dataset_init(&ds);
    log_reader_load_file(tmp_path, &ds, &ok);
    check(ok == 1u, "log_reader_load_file berhasil");
    check(ds.valid_rows == 3u && ds.header_rows == 1u &&
          ds.empty_rows == 1u && ds.comment_rows == 4u &&
          ds.err_cols_rows == 1u && ds.err_value_rows == 1u && ds.truncated_rows == 1u,
          "log_reader klasifikasikan valid, header, kosong, komentar, rusak, terpotong");
    check(ds.mem_init_bytes == 1420 && ds.mem_min_bytes == 280 &&
          ds.mem_last_bytes == 1100 && ds.low_ram_events == 1u,
          "log_reader ekstrak diagnostik #MEM_* dan #LOW_RAM");

    stats_compute(&ds, &sum);
    check(sum.total_records == 3u && sum.valid_fix_records == 3u, "stats total & valid");
    check(sum.warning_epochs == 2u && sum.first_warning_t_sec == 12u, "stats first warning");
    check(sum.emergency_epochs == 1u && sum.first_emergency_t_sec == 13u, "stats first emergency");
    check(sum.min_dist_edge_m == -26 && sum.max_dist_edge_m == 160, "stats min/max dist_edge");

    log_dataset_free(&ds);
    remove(tmp_path);
}

int main(void) {
    test_protocol();
    test_logger();
    test_memory_monitor();
    test_reader_and_stats();

    printf("Result (Module D): %d pass, %d fail\n", pass_cnt, fail_cnt);
    return fail_cnt ? 1 : 0;
}
