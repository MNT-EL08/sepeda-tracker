
#include <string.h>
#include "nmea_parser.h"
 
#define MAX_FIELDS 15

void hex_val (char c, int8_t *i){
    if (c >= 'A' && c <= 'F'){
        *i = c - 'A' + 10;
    }
    else if (c >= 'a' && c <= 'f'){
        *i = c - 'a' + 10;
    }
    else *i = c - '0';
}
static void parse_num(const char *s, uint8_t dec, uint32_t *out, uint8_t *ok)
{
    uint32_t v = 0;
    uint8_t dot = 0, n = 0, digits = 0;

    *ok = 0;
    *out = 0;
    for (; *s; s++) {
        if (*s == '.' && !dot) { 
            dot = 1; 
            continue; 
        }
        if (*s < '0' || *s > '9') return;
        if (dot) {
            if (n >= dec) continue;
            n++;
        }
        if (++digits > 9) return;
        v = v * 10 + (uint32_t)(*s - '0');
    }
    if (!digits) return;
    for (; n < dec; n++) {
        v *= 10;
    }
    *out = v;
    *ok = 1;
}

static void parse_coord(const char *s, const char *hemi, char pos, char neg,
                        int32_t max_e6, int32_t *out, uint8_t *ok)
{
    const char *dot = strchr(s, '.');
    char deg_txt[5];
    uint32_t deg, min_e5;
    size_t n;

    *ok = 0;
    if (!dot || dot - s < 3 || dot - s > 5) return;
    if (hemi[0] != pos && hemi[0] != neg) return;
    n = (size_t)(dot - s) - 2;
    memcpy(deg_txt, s, n);
    deg_txt[n] = '\0';
    parse_num(deg_txt, 0, &deg, ok);
    if (!*ok) return;
    parse_num(s + n, 5, &min_e5, ok);
    if (!*ok) return;

    *ok = 0;
    if (min_e5 >= 6000000UL || deg > 180) return;
    *out = (int32_t)(deg * 1000000UL + (min_e5 + 3) / 6);
    if (*out > max_e6) return;
    if (hemi[0] == neg) *out = -*out;
    *ok = 1;
}

static void parse_time(const char *s, GpsFix *g, uint8_t *ok)
{
    uint32_t v;

    if (!s[0]) {                       
        g->flags |= GPSF_FIELD_MISSING;
        *ok = 1;
        return;
    }
    parse_num(s, 0, &v, ok);
    if (!*ok) return;
    if (v / 10000 >= 24 || (v / 100) % 100 >= 60 || v % 100 > 60) {
        *ok = 0;
        return;
    }
    g->t_sec = (v / 10000) * 3600UL + ((v / 100) % 100) * 60UL + v % 100;
}

static void parse_gga(char **f, GpsFix *g, ParseStatus *st)
{
    uint32_t q, v;
    uint8_t ok, ok_lat, ok_lon;

    parse_time(f[1], g, &ok);
    if (!ok) { *st = PARSE_ERR_RANGE; return; }
    parse_num(f[6], 0, &q, &ok);
    if (!ok) { *st = PARSE_ERR_FIELD; return; }

    parse_num(f[7], 0, &v, &ok);
    if (ok) g->sats = v > 255 ? 255 : (uint8_t)v;
    else    g->flags |= GPSF_FIELD_MISSING;
    parse_num(f[8], 1, &v, &ok);
    g->hdop_x10 = (!ok || v > 255) ? 255 : (uint8_t)v;

    if (q >= 1 && q <= 5) {           
        if (!f[2][0] || !f[4][0]) { *st = PARSE_ERR_FIELD; return; }
        parse_coord(f[2], f[3], 'N', 'S', LAT_MAX_E6, &g->lat_e6, &ok_lat);
        parse_coord(f[4], f[5], 'E', 'W', LON_MAX_E6, &g->lon_e6, &ok_lon);
        if (!ok_lat || !ok_lon) { *st = PARSE_ERR_RANGE; return; }
        g->fix = (q == 2) ? 2 : 1;
    } else {
        g->flags |= GPSF_FIELD_MISSING;
    }
    g->flags |= GPSF_HAVE_GGA;
    *st = PARSE_OK_GGA;
}

static void parse_rmc(char **f, GpsFix *g, ParseStatus *st)
{
    uint32_t knot_x100, cmps;
    uint8_t ok;

    parse_time(f[1], g, &ok);
    if (!ok) { *st = PARSE_ERR_RANGE; return; }
    if (f[2][0] == 'A') g->flags |= GPSF_RMC_ACTIVE;
    parse_num(f[7], 2, &knot_x100, &ok);
    if (ok && knot_x100 < 800000UL) {   
        cmps = knot_x100 * 5144UL / 10000UL;
        g->speed_cmps = cmps > 65535UL ? 65535U : (uint16_t)cmps;
    }
    g->flags |= GPSF_HAVE_RMC;
    *st = PARSE_OK_RMC;
}

void gps_parse_line(const char *line, GpsFix *out, ParseStatus *status)
{
    char copy[NMEA_BUF_LEN], *f[MAX_FIELDS], *p, *star;
    uint8_t n = 0, cs = 0;
    int8_t hi, lo;

    memset(out, 0, sizeof *out);
    out->hdop_x10 = 255;
    if (!line[0]) { *status = PARSE_EMPTY; return; }
    if (strlen(line) >= NMEA_BUF_LEN) { *status = PARSE_ERR_OVERFLOW; return; }
    strcpy(copy, line);

    star = strchr(copy, '*');
    if (copy[0] != '$' || !star || strlen(star) != 3) {
        *status = PARSE_ERR_FORMAT;
        return;
    }
    hex_val(star[1], &hi);
    hex_val(star[2], &lo);
    for (p = copy + 1; p < star; p++) cs ^= (uint8_t)*p;
    if (hi < 0 || lo < 0 || cs != (uint8_t)(hi * 16 + lo)) {
        *status = PARSE_ERR_CHECKSUM;
        return;
    }
    out->flags = GPSF_CHECKSUM_OK;
    *star = '\0';

    f[n++] = copy + 1;                  
    for (p = copy + 1; *p && n < MAX_FIELDS; p++)
        if (*p == ',') { *p = '\0'; f[n++] = p + 1; }

    *status = PARSE_IGNORED;
    if (strlen(f[0]) != 5) return;
    if (!strcmp(f[0] + 2, "GGA")) {     
        if (n < 9) *status = PARSE_ERR_FIELD;
        else parse_gga(f, out, status);
    } else if (!strcmp(f[0] + 2, "RMC")) {
        if (n < 10) *status = PARSE_ERR_FIELD;
        else parse_rmc(f, out, status);
    }
}

static void assemble(NmeaReader *r, GpsFix *out, uint8_t *ready)
{
    GpsFix g;
    ParseStatus st;

    gps_parse_line(r->buf, &g, &st);
    if (st == PARSE_OK_GGA)      { r->gga = g; r->have |= 1; }
    else if (st == PARSE_OK_RMC) { r->rmc = g; r->have |= 2; }
    else {
        if (st >= PARSE_ERR_FORMAT) r->rejected++;
        return;
    }
    if (r->have != 3 || r->gga.t_sec != r->rmc.t_sec) return;

    *out = r->gga;
    out->speed_cmps = r->rmc.speed_cmps;
    out->flags |= r->rmc.flags;
    *ready = 1;
    r->have = 0;
}

void nmea_init(NmeaReader *r)
{
    r->len = 0;
    r->active = 0;
    r->have = 0;
    r->rejected = 0;
}

void nmea_feed_line(NmeaReader *r, const char *line,
                    GpsFix *out, uint8_t *ready)
{
    size_t n = strlen(line);

    *ready = 0;
    while (n && (line[n - 1] == '\r' || line[n - 1] == '\n')) n--;
    if (n == 0) return;
    if (n >= NMEA_BUF_LEN) { r->rejected++; return; }
    memcpy(r->buf, line, n);
    r->buf[n] = '\0';
    assemble(r, out, ready);
}




