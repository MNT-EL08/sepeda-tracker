#ifndef FILTER_H
#define FILTER_H

#include "common_types.h"

#ifdef __cplusplus
extern "C" {
#endif

// inisialisasi state filter (dipanggil sekali saat startup)
void filter_init(FilterState *st);

// proses satu sampel GpsFix -> gating, median-5, EMA Q8, dan hold saat no-fix
void filter_update(FilterState *st, const GpsFix *in, FilteredPos *out);

#ifdef __cplusplus
}
#endif

#endif
