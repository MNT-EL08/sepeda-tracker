// loop utama sistem tracker (A -> B -> C -> D)
#ifndef MAIN_TRACKER_H
#define MAIN_TRACKER_H

#include <stdint.h>
#include "common_types.h"
#include "config.h"
#include "logger.h"
#include "memory_monitor.h"
#include "alert.h"
#include "emergency_if.h"

#ifdef __cplusplus
extern "C" {
#endif

// 0 = stub, 1 = modul real A, B, C aktif
#ifndef TRACKER_USE_REAL_MODULES
#define TRACKER_USE_REAL_MODULES 1
#endif

// state aplikasi statis biar pemakaian SRAM terukur
typedef struct {
    GpsFix          current_fix;
    FilterState     filter_st;
    FilteredPos     filtered_pos;
    GeoState        geo_st;
    GeoResult       geo_res;
    AlertState      alert_st;
    EmergencyStatus em_st;
    LoggerState     logger_st;
    MemStats        mem_st;
    uint32_t        last_tick_ms;
    uint32_t        epoch_count;
    uint8_t         initialized;
} TrackerAppState;

/* Inisialisasi HAL, logger, monitor memori, dan seluruh subsistem. */
void tracker_init(TrackerAppState *app);

/* Satu langkah eksekusi non-blocking (dipanggil berulang di loop()).
 * Polling byte UART dilakukan setiap panggilan; pemrosesan A->B->C->D
 * dieksekusi setiap periode 1000 / GPS_UPDATE_HZ milidetik. */
void tracker_step(TrackerAppState *app);

#ifdef __cplusplus
}
#endif

#endif /* MAIN_TRACKER_H */