#include "filter.h"
#include "outlier_gate.h"
#include <stddef.h>
#include <string.h>

// masukkan sampel baru ke ring buffer jendela median
static void med_push(FilterState *st, int32_t lat, int32_t lon) {
    st->med_lat[st->med_idx] = lat;
    st->med_lon[st->med_idx] = lon;
    st->med_idx = (uint8_t)((st->med_idx + 1u) % MEDIAN_WINDOW);
    if (st->med_n < MEDIAN_WINDOW) st->med_n++;
}

// hitung median dari isi buffer (copy dulu supaya urutan ring buffer tidak rusak)
static void med_calc(const int32_t *buf, uint8_t n, int32_t *out) {
    int32_t tmp[MEDIAN_WINDOW];
    uint8_t i, j;

    for (i = 0; i < n; i++) tmp[i] = buf[i];

    // insertion sort, cukup cepat karena n <= 5
    for (i = 1; i < n; i++) {
        int32_t key = tmp[i];
        j = i;
        while (j > 0 && tmp[j - 1] > key) {
            tmp[j] = tmp[j - 1];
            j--;
        }
        tmp[j] = key;
    }

    if (n & 1u) {
        *out = tmp[n / 2u];
    } else {
        // saat awal-awal n masih genap (2 atau 4), ambil rata-rata dua nilai tengah
        *out = tmp[n / 2u - 1u] + (tmp[n / 2u] - tmp[n / 2u - 1u]) / 2;
    }
}

// update EMA dalam fixed-point Q8: val += alpha * (x - val), dibulatkan ke terdekat
static void ema_step(int32_t *val, int32_t x) {
    int64_t diff = (int64_t)x - (int64_t)(*val);
    int64_t p = diff * EMA_ALPHA_Q8;
    int64_t step = (p >= 0) ? (p + 128) / 256 : (p - 128) / 256;
    *val = (int32_t)((int64_t)(*val) + step);
}

void filter_init(FilterState *st) {
    if (!st) return;
    memset(st, 0, sizeof(*st));
}

void filter_update(FilterState *st, const GpsFix *in, FilteredPos *out) {
    uint8_t dec = GATE_REJECT_NOFIX;
    int32_t mlat = 0, mlon = 0;

    if (!st || !in || !out) return;

    gate_eval(st, in, &dec);

    // kasus 1: no-fix atau data buruk
    if (dec == GATE_REJECT_NOFIX) {
        if (st->nofix_s < 255u) st->nofix_s++;

        out->t_sec = in->t_sec;
        out->accepted = 0;
        if (st->have_last && st->ema_init && st->nofix_s <= NOFIX_TIMEOUT_S) {
            // hilang sinyal sebentar -> tahan posisi terakhir (hold)
            out->lat_e6 = st->ema_lat_e6;
            out->lon_e6 = st->ema_lon_e6;
            out->valid = 1;
            out->held = 1;
            out->no_fix = 0;
        } else {
            // belum pernah dapat fix atau sudah lewat timeout -> tandai no_fix
            out->lat_e6 = st->ema_init ? st->ema_lat_e6 : 0;
            out->lon_e6 = st->ema_init ? st->ema_lon_e6 : 0;
            out->valid = 0;
            out->held = 0;
            out->no_fix = 1;
        }
        return;
    }

    // kasus 2: lompatan posisi tidak wajar -> tolak dan tahan posisi lama
    if (dec == GATE_REJECT_SPEED) {
        st->nofix_s = 0;
        if (st->reject_count < 255u) st->reject_count++;

        out->lat_e6 = st->ema_lat_e6;
        out->lon_e6 = st->ema_lon_e6;
        out->t_sec = in->t_sec;
        out->valid = 1;
        out->accepted = 0;
        out->held = 1;
        out->no_fix = 0;
        return;
    }

    // kasus 3 & 4: sampel diterima (normal atau re-anchor)
    st->nofix_s = 0;
    st->reject_count = 0;
    st->last_lat_e6 = in->lat_e6;
    st->last_lon_e6 = in->lon_e6;
    st->last_t_sec = in->t_sec;
    st->have_last = 1;

    if (dec == GATE_REANCHOR) {
        // reset jendela median & EMA langsung ke posisi baru
        st->med_n = 0;
        st->med_idx = 0;
        med_push(st, in->lat_e6, in->lon_e6);
        st->ema_lat_e6 = in->lat_e6;
        st->ema_lon_e6 = in->lon_e6;
        st->ema_init = 1;
    } else {
        // jalur normal: median dulu buat buang spike kecil, lalu haluskan pakai EMA
        med_push(st, in->lat_e6, in->lon_e6);
        med_calc(st->med_lat, st->med_n, &mlat);
        med_calc(st->med_lon, st->med_n, &mlon);

        if (!st->ema_init) {
            st->ema_lat_e6 = mlat;
            st->ema_lon_e6 = mlon;
            st->ema_init = 1;
        } else {
            ema_step(&st->ema_lat_e6, mlat);
            ema_step(&st->ema_lon_e6, mlon);
        }
    }

    out->lat_e6 = st->ema_lat_e6;
    out->lon_e6 = st->ema_lon_e6;
    out->t_sec = in->t_sec;
    out->valid = 1;
    out->accepted = 1;
    out->held = 0;
    out->no_fix = 0;
}
