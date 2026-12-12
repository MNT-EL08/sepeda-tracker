#ifndef OUTLIER_GATE_H
#define OUTLIER_GATE_H

#include <stdint.h>
#include "common_types.h"

#ifdef __cplusplus
extern "C" {
#endif

// hasil keputusan gating
#define GATE_ACCEPT        0u  // sampel lolos semua cek
#define GATE_REJECT_NOFIX  1u  // data invalid / no-fix / kualitas buruk
#define GATE_REJECT_SPEED  2u  // lompatan posisi melebihi batas kecepatan
#define GATE_REANCHOR      3u  // ditolak beruntun >= REANCHOR_REJECTS, reset jangkar

// cek kualitas dasar sampel dari modul A (valid, fix, sats, hdop, rentang koordinat)
void gate_check_quality(const GpsFix *in, uint8_t *ok);

// evaluasi apakah sampel diterima, ditolak, atau memicu re-anchor
void gate_eval(const FilterState *st, const GpsFix *in, uint8_t *decision);

#ifdef __cplusplus
}
#endif

#endif
