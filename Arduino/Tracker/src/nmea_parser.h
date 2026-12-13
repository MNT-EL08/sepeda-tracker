//parse data dari nmea menjadi GPSFIX
#ifndef NMEA_PARSER_H
#define NMEA_PARSER_H
#include "common_types.h"
#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    char     buf[NMEA_BUF_LEN];
    uint8_t  len, active, have;
    uint16_t rejected;            
    GpsFix   gga, rmc;            
} NmeaReader;

void gps_parse_line(const char *line, GpsFix *out, ParseStatus *status);
void nmea_init(NmeaReader *r);
void nmea_feed_line(NmeaReader *r, const char *line, GpsFix *out, uint8_t *ready);

#ifdef __cplusplus
}
#endif
#endif
