// Hardware Abstraction Layer biar kode C inti bisa jalan di Arduino maupun PC
#ifndef HAL_H
#define HAL_H

#include <stdint.h>
#include "config.h"

#ifdef __cplusplus
extern "C" {
#endif

// baca data PROGMEM (flash di AVR, RAM biasa di PC)
#if defined(__AVR__)
  #include <avr/pgmspace.h>
  #define GEO_PROGMEM        PROGMEM
  #define GEO_READ_I32(addr) ((int32_t)pgm_read_dword(addr))
  #define GEO_READ_I16(addr) ((int16_t)pgm_read_word(addr))
#else
  #define GEO_PROGMEM
  #define GEO_READ_I32(addr) (*(addr))
  #define GEO_READ_I16(addr) (*(addr))
#endif

void hal_init(void);
void hal_uart_read_byte(uint8_t *byte, uint8_t *got);
void hal_millis(uint32_t *ms);
void hal_log_write(const char *buf, uint16_t len);
void hal_emergency_set(uint8_t level);
void hal_warning_set(uint8_t level);
void hal_free_ram(uint16_t *bytes);

#ifdef __cplusplus
}
#endif

#endif
