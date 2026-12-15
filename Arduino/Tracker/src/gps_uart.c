#include <string.h>
#include "gps_uart.h"
#include "nmea_parser.h"
#include "hal.h"

static char       s_line[NMEA_BUF_LEN];
static uint8_t    s_len;
static uint8_t    s_active;          
static uint16_t   s_overflow;        
static uint32_t   s_epochs;          
static uint8_t    s_have_epoch;
static uint32_t   s_last_epoch_ms;
static uint32_t   s_last_t_sec;
static NmeaReader s_reader;

static void handle_line(GpsFix *fix, uint32_t now_ms)
{
    GpsFix parsed;
    uint8_t ready = 0u;

    s_line[s_len] = '\0';
    nmea_feed_line(&s_reader, s_line, &parsed, &ready);
    if (ready != 0u) {
        *fix = parsed;
        s_have_epoch = 1u;
        s_last_epoch_ms = now_ms;
        s_last_t_sec = parsed.t_sec;
        s_epochs++;
    }
}

static void handle_byte(uint8_t b, GpsFix *fix, uint32_t now_ms)
{
    if (b == (uint8_t)'$') {
        if (s_active != 0u) {
            s_reader.rejected++;
        }
        s_active = 1u;
        s_len = 0u;
        s_line[s_len++] = '$';
    } else if (s_active == 0u) {
        return;                              
    } else if (b == (uint8_t)'\r' || b == (uint8_t)'\n') {
        s_active = 0u;
        if (s_len > 1u) {
            handle_line(fix, now_ms);
        }
        s_len = 0u;
    } else if (s_len < (uint8_t)(NMEA_BUF_LEN - 1)) {
        s_line[s_len++] = (char)b;
    } else {
        s_active = 0u;                       
        s_len = 0u;
        s_overflow++;
    }
}

void gps_uart_init(void)
{
    memset(s_line, 0, sizeof s_line);
    s_len = 0u;
    s_active = 0u;
    s_overflow = 0u;
    s_epochs = 0u;
    s_have_epoch = 0u;
    s_last_epoch_ms = 0u;
    s_last_t_sec = 0u;
    nmea_init(&s_reader);
}

void gps_uart_poll(GpsFix *fix)
{
    uint8_t i, b = 0u, got = 0u;
    uint32_t now_ms = 0u;

    if (fix == NULL) {
        return;
    }
    hal_millis(&now_ms);

    for (i = 0u; i < 128u; i++) {
        hal_uart_read_byte(&b, &got);
        if (got == 0u) {
            break;
        }
        handle_byte(b, fix, now_ms);
    }

    if (s_have_epoch != 0u &&
        (uint32_t)(now_ms - s_last_epoch_ms) > 2500UL) {
        fix->fix = 0u;
        fix->flags = 0u;
        fix->sats = 0u;
        fix->hdop_x10 = 255u;
        fix->t_sec = (s_last_t_sec + (uint32_t)((now_ms - s_last_epoch_ms) / 1000UL)) % 86400UL;
    }
}

void gps_uart_get_stats(uint16_t *rejected, uint16_t *overflow, uint32_t *epochs)
{
    if (rejected != NULL) { *rejected = s_reader.rejected; }
    if (overflow != NULL) { *overflow = s_overflow; }
    if (epochs   != NULL) { *epochs   = s_epochs; }
}

