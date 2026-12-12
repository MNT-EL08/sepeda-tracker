/*
 * hal_arduino.cpp - Implementasi Hardware Abstraction Layer untuk Arduino (AVR).
 *
 * Pembungkus tipis antara kontrak C murni (hal.h) dan pustaka Arduino.
 * Semua fungsi mengikuti aturan bertipe void dengan output melalui pointer.
 */
#if defined(ARDUINO)

#include <Arduino.h>
#include <SoftwareSerial.h>
#include "hal.h"
#include "config.h"

/* UART perangkat lunak ke modul GPS (contoh: NEO-6M pada Arduino Uno) */
static SoftwareSerial g_gps_serial(PIN_GPS_RX, PIN_GPS_TX);

#if defined(__AVR__)
extern int __heap_start;
extern int *__brkval;
#endif

extern "C" {

void hal_init(void) {
    pinMode(PIN_EMERGENCY, OUTPUT);
    digitalWrite(PIN_EMERGENCY, LOW);

    pinMode(PIN_WARNING, OUTPUT);
    digitalWrite(PIN_WARNING, LOW);

    Serial.begin(PC_BAUD);
    g_gps_serial.begin(GPS_BAUD);
}

void hal_uart_read_byte(uint8_t *byte, uint8_t *got) {
    if (got == NULL) {
        return;
    }
    *got = 0u;

    if (byte == NULL) {
        return;
    }

    if (g_gps_serial.available() > 0) {
        int c = g_gps_serial.read();
        if (c >= 0) {
            *byte = (uint8_t)c;
            *got = 1u;
        }
    }
}

void hal_millis(uint32_t *ms) {
    if (ms != NULL) {
        *ms = (uint32_t)millis();
    }
}

void hal_log_write(const char *buf, uint16_t len) {
    if (buf == NULL || len == 0u) {
        return;
    }
    Serial.write((const uint8_t *)buf, (size_t)len);
}

void hal_emergency_set(uint8_t level) {
    digitalWrite(PIN_EMERGENCY, (level != 0u) ? HIGH : LOW);
}

void hal_warning_set(uint8_t level) {
    digitalWrite(PIN_WARNING, (level != 0u) ? HIGH : LOW);
}

void hal_free_ram(uint16_t *bytes) {
    if (bytes == NULL) {
        return;
    }

#if defined(__AVR__)
    int stack_top = 0;
    int heap_end = (__brkval == 0) ? (int)&__heap_start : (int)__brkval;
    int free_mem = (int)&stack_top - heap_end;

    if (free_mem <= 0) {
        *bytes = 0u;
    } else if (free_mem > 65535) {
        *bytes = 0xFFFFu;
    } else {
        *bytes = (uint16_t)free_mem;
    }
#else
    /* Non-AVR fallback */
    *bytes = 0xFFFFu;
#endif
}

} /* extern "C" */

#endif /* ARDUINO */