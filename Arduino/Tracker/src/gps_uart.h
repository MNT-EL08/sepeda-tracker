#ifndef GPS_UART_H
#define GPS_UART_H

#include <stdint.h>
#include "common_types.h"
#include "config.h"

#ifdef __cplusplus
extern "C" {
#endif

void gps_uart_init(void);

void gps_uart_poll(GpsFix *fix);

void gps_uart_get_stats(uint16_t *rejected, uint16_t *overflow, uint32_t *epochs);

#ifdef __cplusplus
}
#endif

#endif 
