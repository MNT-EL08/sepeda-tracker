#include "gps_validate.h"

void gps_validate(GpsFix *f)
{
    const uint8_t need = GPSF_CHECKSUM_OK | GPSF_HAVE_GGA |
                         GPSF_HAVE_RMC | GPSF_RMC_ACTIVE;

    f->flags &= (uint8_t)~(GPSF_VALID | GPSF_QUALITY_BAD);
    if (f->sats < MIN_SATS || f->hdop_x10 > HDOP_MAX_X10)
        f->flags |= GPSF_QUALITY_BAD;

    if ((f->flags & need) != need) return;
    if (f->flags & (GPSF_QUALITY_BAD | GPSF_FIELD_MISSING)) return;
    if (f->fix == 0) return;
    if (f->lat_e6 > LAT_MAX_E6 || f->lat_e6 < -LAT_MAX_E6) return;
    if (f->lon_e6 > LON_MAX_E6 || f->lon_e6 < -LON_MAX_E6) return;
    f->flags |= GPSF_VALID;
}

