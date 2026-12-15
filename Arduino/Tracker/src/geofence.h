#ifndef GEOFENCE_H
#define GEOFENCE_H

#include <stdint.h>
#include "config.h"
#include "common_types.h"
#include "geo_polygon_data.h"

#ifdef __cplusplus
extern "C" {
#endif

void geofence_init(GeoState *state);

/*
Catatan perilaku:
- Jika pos == NULL, state == NULL, atau out == NULL: aman keluar tanpa operasi.
- Jika !(pos->valid) atau pos->no_fix: masuk/bertahan di TS_NO_FIX,
  mereset hitungan konfirmasi keluar/masuk, dan TIDAK memicu emergency baru
  dari kondisi no-fix saja.
- Jika posisi valid dan punya fix: menghitung status di dalam/luar poligon,
  jarak ke tepi terdekat dalam meter (dist_edge_m, positif di dalam,
  negatif di luar, dijenuhkan ke +-32767), zona penyangga GEO_MARGIN_M,
  konfirmasi N_OUTSIDE_CONFIRM / N_INSIDE_CONFIRM, serta eskalasi
  warning -> emergency setelah EMERGENCY_DELAY_S detik di OUTSIDE_CONFIRMED.
*/

void geofence_update(GeoState *state,
                     const FilteredPos *pos,
                     uint16_t dt_s,
                     GeoResult *out);

#ifdef __cplusplus
}
#endif

#endif