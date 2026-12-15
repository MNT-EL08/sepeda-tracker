/*
 * main_tracker.c - Implementasi loop utama A -> B -> C -> D.
 */
#include "main_tracker.h"
#include "hal.h"
#include <string.h>

#if TRACKER_USE_REAL_MODULES
  /* Sertakan header modul A, B, dan C setelah PR masing-masing di-merge */
  #include "gps_uart.h"
  #include "nmea_parser.h"
  #include "gps_validate.h"
  #include "filter.h"
  #include "geofence.h"
  #include "alert.h"
  #include "emergency_if.h"
#else
/* ================================================================== */
/* Stub sementara untuk pengujian mandiri D sebelum A, B, C selesai   */
/* ================================================================== */

static void stub_acq_poll(void) {
    uint8_t byte = 0u;
    uint8_t got = 0u;

    /* Tetap kuras byte UART jika modul GPS terpasang saat uji stub */
    do {
        hal_uart_read_byte(&byte, &got);
    } while (got != 0u);
}

static void stub_acq_get_fix(uint32_t epoch, GpsFix *out) {
    if (out == NULL) {
        return;
    }

    /* Simulasi sepeda bergerak ke selatan dari titik referensi ITB Ganesha:
     * ~30 unit lat_e6 per detik (~3.3 m/s) */
    out->lat_e6     = GEO_REF_LAT_E6 - (int32_t)(epoch * 30u);
    out->lon_e6     = GEO_REF_LON_E6 + (int32_t)((epoch % 5u) * 2u);
    out->t_sec      = (36000UL + epoch) % 86400UL; /* mulai pukul 10:00:00 UTC */
    out->speed_cmps = 330u;
    out->fix        = 1u;
    out->sats       = 8u;
    out->hdop_x10   = 12u; /* HDOP 1.2 */
    out->flags      = (uint8_t)(GPSF_VALID | GPSF_CHECKSUM_OK |
                                GPSF_HAVE_GGA | GPSF_HAVE_RMC | GPSF_RMC_ACTIVE);
}

static void stub_filter_update(FilterState *st,
                               const GpsFix *in,
                               FilteredPos *out) {
    if (st == NULL || in == NULL || out == NULL) {
        return;
    }

    st->last_lat_e6 = in->lat_e6;
    st->last_lon_e6 = in->lon_e6;
    st->last_t_sec  = in->t_sec;
    st->have_last   = 1u;

    out->lat_e6   = in->lat_e6;
    out->lon_e6   = in->lon_e6;
    out->t_sec    = in->t_sec;
    out->valid    = ((in->flags & GPSF_VALID) != 0u) ? 1u : 0u;
    out->accepted = out->valid;
    out->held     = 0u;
    out->no_fix   = (in->fix == 0u) ? 1u : 0u;
}

static void stub_geofence_check(const FilteredPos *pos,
                                GeoState *st,
                                GeoResult *out) {
    int32_t delta_lat_e6;
    int32_t dist_m;

    if (pos == NULL || st == NULL || out == NULL) {
        return;
    }

    if (pos->no_fix != 0u || pos->valid == 0u) {
        st->state = TS_NO_FIX;
        out->inside = 0u;
        out->near_boundary = 0u;
        out->warning = 0u;
        out->emergency = st->emergency_latched;
        out->dist_edge_m = 0;
        out->state = st->state;
        return;
    }

    /* Anggap batas selatan kampus berada 60 m dari GEO_REF_LAT_E6 */
    delta_lat_e6 = GEO_REF_LAT_E6 - pos->lat_e6;
    dist_m = 60 - ((delta_lat_e6 * (int32_t)GEO_MM_PER_E6_LAT) / 1000);

    if (dist_m > 32767) { dist_m = 32767; }
    if (dist_m < -32767) { dist_m = -32767; }
    out->dist_edge_m = (int16_t)dist_m;

    if (dist_m >= (int32_t)GEO_MARGIN_M) {
        st->outside_count = 0u;
        st->outside_s = 0u;
        st->state = TS_TRACKING_INSIDE;
        out->inside = 1u;
        out->near_boundary = 0u;
        out->warning = 0u;
    } else if (dist_m >= 0) {
        st->outside_count = 0u;
        st->outside_s = 0u;
        st->state = TS_NEAR_BOUNDARY;
        out->inside = 1u;
        out->near_boundary = 1u;
        out->warning = 0u;
    } else {
        out->inside = 0u;
        out->near_boundary = 0u;
        if (st->outside_count < 255u) {
            st->outside_count++;
        }
        if (st->outside_count < (uint8_t)N_OUTSIDE_CONFIRM) {
            st->state = TS_OUTSIDE_PENDING;
            out->warning = 0u;
        } else {
            st->state = TS_OUTSIDE_CONFIRMED;
            out->warning = 1u;
            if (st->outside_s >= (uint16_t)EMERGENCY_DELAY_S) {
                st->emergency_latched = 1u;
            } else {
                st->outside_s++;
            }
        }
    }

    out->emergency = st->emergency_latched;
    out->state = st->state;
}
#endif /* TRACKER_USE_REAL_MODULES */

/* ---- Helper Internal ---------------------------------------------- */

static void build_log_record(const GpsFix *fix,
                             const FilteredPos *filt,
                             const GeoResult *geo,
                             LogRecord *rec) {
    if (rec == NULL) {
        return;
    }
    memset(rec, 0, sizeof(*rec));

    if (fix != NULL) {
        rec->t_sec      = fix->t_sec;
        rec->lat_raw_e6 = fix->lat_e6;
        rec->lon_raw_e6 = fix->lon_e6;
        rec->fix        = fix->fix;
        rec->sats       = fix->sats;
        rec->hdop_x10   = fix->hdop_x10;
    }

    if (filt != NULL) {
        if (filt->t_sec != 0u) {
            rec->t_sec = filt->t_sec;
        }
        rec->lat_filt_e6 = filt->lat_e6;
        rec->lon_filt_e6 = filt->lon_e6;
    }

    if (geo != NULL) {
        rec->dist_edge_m = geo->dist_edge_m;
        rec->state       = (uint8_t)geo->state;
        rec->warning     = geo->warning;
        rec->emergency   = geo->emergency;
    }
}

/* ---- API Publik --------------------------------------------------- */

void tracker_init(TrackerAppState *app) {
    if (app == NULL) {
        return;
    }

    memset(app, 0, sizeof(*app));
    hal_init();
    logger_init(&app->logger_st);
    mem_mon_init(&app->mem_st);

#if TRACKER_USE_REAL_MODULES
    /* Inisialisasi modul A, B, C ketika sudah terintegrasi */
    gps_uart_init();
    filter_init(&app->filter_st);
    geofence_init(&app->geo_st);
    alert_init(&app->alert_st);
    emergency_if_init(&app->em_st);
#endif

    hal_millis(&app->last_tick_ms);
    app->initialized = 1u;
}

void tracker_step(TrackerAppState *app) {
    uint32_t now_ms = 0u;
    const uint32_t period_ms = 1000UL / (uint32_t)GPS_UPDATE_HZ;

    if (app == NULL || app->initialized == 0u) {
        return;
    }

    /* 1. Polling UART non-blocking setiap iterasi agar tidak kehilangan byte */
#if TRACKER_USE_REAL_MODULES
    gps_uart_poll(&app->current_fix);
#else
    stub_acq_poll();
#endif

    /* 2. Cek jadwal siklus 1 Hz */
    hal_millis(&now_ms);
    if ((uint32_t)(now_ms - app->last_tick_ms) < period_ms) {
        return;
    }

    /* Geser timestamp tick secara presisi tanpa akumulasi drift */
    if ((uint32_t)(now_ms - app->last_tick_ms) >= (period_ms * 2UL)) {
        app->last_tick_ms = now_ms;
    } else {
        app->last_tick_ms += period_ms;
    }

    /* 3. Jalankan pipeline A -> B -> C */
#if TRACKER_USE_REAL_MODULES
    {
        const uint16_t dt_s = (period_ms >= 1000UL) ? (uint16_t)(period_ms / 1000UL) : 1u;

        gps_validate(&app->current_fix);
        filter_update(&app->filter_st, &app->current_fix, &app->filtered_pos);
        geofence_update(&app->geo_st, &app->filtered_pos, dt_s, &app->geo_res);
        alert_update(&app->alert_st, &app->geo_res);
        emergency_if_update(&app->em_st,
                            &app->geo_res,
                            app->filtered_pos.t_sec,
                            app->geo_st.outside_s);
        hal_warning_set(app->alert_st.warning_active);
        hal_emergency_set(app->em_st.active);
    }
#else
    stub_acq_get_fix(app->epoch_count, &app->current_fix);
    stub_filter_update(&app->filter_st, &app->current_fix, &app->filtered_pos);
    stub_geofence_check(&app->filtered_pos, &app->geo_st, &app->geo_res);
    hal_warning_set(app->geo_res.warning);
    hal_emergency_set(app->geo_res.emergency);
#endif

    /* 4. Susun record log, kirim via serial, dan pantau sisa SRAM (Modul D) */
    {
        LogRecord rec;
        uint8_t dropped = 0u;
        uint8_t low_ram = 0u;

        build_log_record(&app->current_fix,
                         &app->filtered_pos,
                         &app->geo_res,
                         &rec);
        logger_log_now(&app->logger_st, &rec, &dropped);
        mem_mon_sample(&app->mem_st, &low_ram);
    }

#if TRACKER_USE_REAL_MODULES
    /* Reset current_fix setelah dicatat agar putus sinyal tidak mengulang fix basi */
    memset(&app->current_fix, 0, sizeof(app->current_fix));
#endif

    app->epoch_count++;
}