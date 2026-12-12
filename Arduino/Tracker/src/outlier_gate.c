#include "outlier_gate.h"
#include "geo_math.h"
#include <stddef.h>

// pastikan flag valid, ada fix, jumlah satelit & HDOP memenuhi batas di config.h
void gate_check_quality(const GpsFix *in, uint8_t *ok) {
    if (!ok) return;
    *ok = 0;
    if (!in) return;

    if (!(in->flags & GPSF_VALID) || (in->flags & GPSF_QUALITY_BAD)) return;
    if (in->fix == 0 || in->sats < MIN_SATS || in->hdop_x10 > HDOP_MAX_X10) return;
    if (in->lat_e6 < -LAT_MAX_E6 || in->lat_e6 > LAT_MAX_E6) return;
    if (in->lon_e6 < -LON_MAX_E6 || in->lon_e6 > LON_MAX_E6) return;

    *ok = 1;
}

void gate_eval(const FilterState *st, const GpsFix *in, uint8_t *decision) {
    uint8_t ok = 0;
    uint32_t dist = 0;
    uint32_t dt = 0;
    uint64_t limit;

    if (!decision) return;
    *decision = GATE_REJECT_NOFIX;
    if (!st || !in) return;

    gate_check_quality(in, &ok);
    if (!ok) return;

    // kalau ini fix valid pertama, langsung terima sebagai titik awal
    if (!st->have_last) {
        *decision = GATE_ACCEPT;
        return;
    }

    // hitung jarak dan dt dari sampel valid terakhir untuk speed gating
    geo_dist_cm(st->last_lat_e6, st->last_lon_e6, in->lat_e6, in->lon_e6, &dist);
    geo_dt_sec(st->last_t_sec, in->t_sec, &dt);

    // batas jarak wajar = v_maks * dt + slack derau GPS
    limit = (uint64_t)GATE_MAX_SPEED_CMPS * (uint64_t)dt + (uint64_t)GATE_SLACK_CM;
    if ((uint64_t)dist <= limit) {
        *decision = GATE_ACCEPT;
        return;
    }

    // kalau sudah ditolak beruntun sampai batas re-anchor, terima supaya filter ga stuck
    if (st->reject_count + 1u >= REANCHOR_REJECTS) {
        *decision = GATE_REANCHOR;
    } else {
        *decision = GATE_REJECT_SPEED;
    }
}
