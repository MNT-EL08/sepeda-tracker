// unit test modul B (geo_math, outlier_gate, filter) untuk dijalankan di PC
#include <stdio.h>
#include <stdint.h>
#include <math.h>
#include "common_types.h"
#include "geo_math.h"
#include "outlier_gate.h"
#include "filter.h"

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

static void set_fix(GpsFix *f, int32_t lat, int32_t lon, uint32_t t,
                    uint8_t fix, uint8_t sats, uint8_t hdop, uint8_t flags) {
    f->lat_e6 = lat;
    f->lon_e6 = lon;
    f->t_sec = t;
    f->speed_cmps = 0;
    f->fix = fix;
    f->sats = sats;
    f->hdop_x10 = hdop;
    f->flags = flags;
}

// uji akar integer, jarak equirectangular, dan selisih waktu
static void test_math(void) {
    uint32_t r = 0, d = 0, dt = 0;

    geo_isqrt(0, &r);       check(r == 0, "isqrt 0");
    geo_isqrt(9, &r);       check(r == 3, "isqrt 9");
    geo_isqrt(1000000, &r); check(r == 1000, "isqrt 1e6");

    geo_dist_cm(GEO_REF_LAT_E6, GEO_REF_LON_E6, GEO_REF_LAT_E6 + 1000, GEO_REF_LON_E6, &d);
    check(d == 11100, "dist lat 1000");

    geo_dist_cm(GEO_REF_LAT_E6, GEO_REF_LON_E6, GEO_REF_LAT_E6, GEO_REF_LON_E6 + 1000, &d);
    check(d == 11000, "dist lon 1000");

    // lompatan ekstrem antar benua tidak boleh overflow
    geo_dist_cm(-6891500, 107610700, 51507400, -127800, &d);
    check(d > 1000000000UL, "dist far no overflow");

    geo_dt_sec(100, 105, &dt);    check(dt == 5, "dt normal");
    geo_dt_sec(86399, 2, &dt);    check(dt == 3, "dt rollover");
    geo_dt_sec(500, 495, &dt);    check(dt == 0, "dt backward");
}

// uji quality gating, penolakan lompatan 500 m, dan re-anchor di sampel ke-5
static void test_gate_and_jump(void) {
    FilterState st;
    GpsFix f;
    FilteredPos out;
    uint8_t i, ok = 0;
    uint8_t gf = GPSF_VALID | GPSF_CHECKSUM_OK | GPSF_HAVE_GGA | GPSF_HAVE_RMC | GPSF_RMC_ACTIVE;
    int32_t base_lat = GEO_REF_LAT_E6;
    int32_t base_lon = GEO_REF_LON_E6;
    int32_t jump_lat = GEO_REF_LAT_E6 + 4500; // sekitar +500 m ke utara

    set_fix(&f, base_lat, base_lon, 1000, 1, 3, 12, gf);
    gate_check_quality(&f, &ok);
    check(ok == 0, "reject low sats");

    set_fix(&f, base_lat, base_lon, 1000, 1, 8, 55, gf);
    gate_check_quality(&f, &ok);
    check(ok == 0, "reject high hdop");

    filter_init(&st);

    set_fix(&f, base_lat, base_lon, 1000, 1, 8, 12, gf);
    filter_update(&st, &f, &out);
    check(out.valid && out.accepted && !out.held, "first fix");

    // lompatan sesaat 500 m harus ditolak & posisi ditahan
    set_fix(&f, jump_lat, base_lon, 1001, 1, 8, 12, gf);
    filter_update(&st, &f, &out);
    check(out.valid && !out.accepted && out.held && out.lat_e6 == base_lat, "reject jump 500m");

    // kembali normal -> reject_count harus balik 0
    set_fix(&f, base_lat + 10, base_lon, 1002, 1, 8, 12, gf);
    filter_update(&st, &f, &out);
    check(out.accepted && st.reject_count == 0, "recover after jump");

    // 4 kali pertama ditolak, sampel ke-5 memicu re-anchor
    for (i = 0; i < REANCHOR_REJECTS - 1; i++) {
        set_fix(&f, jump_lat, base_lon, 1003 + i, 1, 8, 12, gf);
        filter_update(&st, &f, &out);
        check(!out.accepted && out.held, "before reanchor");
    }
    set_fix(&f, jump_lat, base_lon, 1003 + REANCHOR_REJECTS - 1, 1, 8, 12, gf);
    filter_update(&st, &f, &out);
    check(out.accepted && !out.held && out.lat_e6 == jump_lat, "reanchor trigger");
}

// uji no-fix awal, hold saat no-fix sebentar, dan timeout > NOFIX_TIMEOUT_S
static void test_nofix(void) {
    FilterState st;
    GpsFix f;
    FilteredPos out;
    uint8_t i;
    uint8_t gf = GPSF_VALID | GPSF_CHECKSUM_OK | GPSF_HAVE_GGA | GPSF_HAVE_RMC | GPSF_RMC_ACTIVE;

    filter_init(&st);

    set_fix(&f, 0, 0, 2000, 0, 0, 255, 0);
    filter_update(&st, &f, &out);
    check(!out.valid && out.no_fix && !out.held, "init nofix");

    set_fix(&f, GEO_REF_LAT_E6, GEO_REF_LON_E6, 2001, 1, 7, 14, gf);
    filter_update(&st, &f, &out);
    check(out.valid && out.accepted, "valid fix");

    for (i = 1; i <= NOFIX_TIMEOUT_S; i++) {
        set_fix(&f, 0, 0, 2001 + i, 0, 2, 255, 0);
        filter_update(&st, &f, &out);
        check(out.valid && out.held && !out.no_fix, "hold during short nofix");
    }

    set_fix(&f, 0, 0, 2001 + NOFIX_TIMEOUT_S + 1, 0, 1, 255, 0);
    filter_update(&st, &f, &out);
    check(!out.valid && !out.held && out.no_fix, "timeout to nofix");
}

// uji diam 120 sampel dengan derau sintetis + 2 spike kecil
static void test_stationary(void) {
    FilterState st;
    GpsFix f;
    FilteredPos out;
    uint32_t i, rng = 123456789UL;
    uint8_t gf = GPSF_VALID | GPSF_CHECKSUM_OK | GPSF_HAVE_GGA | GPSF_HAVE_RMC | GPSF_RMC_ACTIVE;
    double raw_sq = 0.0, filt_sq = 0.0, raw_max = 0.0, filt_max = 0.0;

    filter_init(&st);

    for (i = 0; i < 120; i++) {
        int32_t nlat, nlon, rlat, rlon;
        uint32_t dr = 0, df = 0;
        double rm, fm;

        // generator derau sederhana +/- 35 u-deg (~3.9 m)
        rng = rng * 1664525UL + 1013904223UL;
        nlat = (int32_t)((rng >> 16) % 71UL) - 35;
        rng = rng * 1664525UL + 1013904223UL;
        nlon = (int32_t)((rng >> 16) % 71UL) - 35;

        // sisipkan 2 spike yang masih lolos speed gate untuk tes median filter
        if (i == 40 || i == 85) {
            nlat = 80;
            nlon = -80;
        }

        rlat = GEO_REF_LAT_E6 + nlat;
        rlon = GEO_REF_LON_E6 + nlon;

        set_fix(&f, rlat, rlon, 3000 + i, 1, 9, 11, gf);
        filter_update(&st, &f, &out);

        geo_dist_cm(GEO_REF_LAT_E6, GEO_REF_LON_E6, rlat, rlon, &dr);
        geo_dist_cm(GEO_REF_LAT_E6, GEO_REF_LON_E6, out.lat_e6, out.lon_e6, &df);

        rm = dr / 100.0;
        fm = df / 100.0;
        raw_sq += rm * rm;
        filt_sq += fm * fm;
        if (rm > raw_max) raw_max = rm;
        if (fm > filt_max) filt_max = fm;
    }

    printf("Stationary: raw RMS=%.2fm max=%.2fm | filt RMS=%.2fm max=%.2fm\n",
           sqrt(raw_sq / 120.0), raw_max, sqrt(filt_sq / 120.0), filt_max);
    printf("Size: FilterState=%u B, FilteredPos=%u B\n",
           (unsigned)sizeof(FilterState), (unsigned)sizeof(FilteredPos));

    check(sqrt(filt_sq / 120.0) < sqrt(raw_sq / 120.0) * 0.6, "rms reduced");
    check(filt_max < raw_max * 0.5, "max spike reduced");
}

int main(void) {
    test_math();
    test_gate_and_jump();
    test_nofix();
    test_stationary();

    printf("Result: %d pass, %d fail\n", pass_cnt, fail_cnt);
    return fail_cnt ? 1 : 0;
}
