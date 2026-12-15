#ifndef GEO_POLYGON_DATA_H
#define GEO_POLYGON_DATA_H

#include <stdint.h>
#include "config.h"
#include "common_types.h"

#if defined(ARDUINO_ARCH_AVR) || defined(__AVR__)
  #include <avr/pgmspace.h>
#else
  #ifndef PROGMEM
    #define PROGMEM
  #endif
  #ifndef pgm_read_dword
    #define pgm_read_dword(addr) (*(const uint32_t *)(addr))
  #endif
#endif

#if defined(POLY_MAX_POINTS) && (POLY_MAX_POINTS < 12)
  #error "POLY_MAX_POINTS pada config.h harus >= 12 untuk poligon 12 titik"
#endif

typedef struct {
    int32_t lat_e6;
    int32_t lon_e6;
} GeoPolyPoint;

//Jumlah titik aktif polygon batas Kampus Ganesha
#define GEO_GANESHA_POINT_COUNT 12U

//12 titik poligon batas Kampus Ganesha ITB dalam derajat x 1e6 (int32_t)
static const GeoPolyPoint GEO_GANESHA_POLY[GEO_GANESHA_POINT_COUNT] PROGMEM = {
    { -6892950L, 107610450L }, /* 0. Gerbang Utama Selatan (kalibrasi GPS lapangan) */
    { -6892990L, 107608650L }, /* 1. Sudut Barat Daya (kalibrasi GPS lapangan) */
    { -6891350L, 107608450L }, /* 2. Gerbang Barat / Teknik Sipil (Jl. Tamansari) */
    { -6889400L, 107608350L }, /* 3. Sisi Barat Utara (Dekat PAU / FSRD) */
    { -6888250L, 107608600L }, /* 4. Sudut Barat Laut (Arah Sabuga / Gelap Nyawang) */
    { -6887950L, 107610300L }, /* 5. Batas Utara Tengah (Belakang Sabuga / Tunnel) */
    { -6888200L, 107612150L }, /* 6. Sudut Timur Laut (Dekat Jl. Sangkuriang / Cisitu) */
    { -6889650L, 107612550L }, /* 7. Sisi Timur Utara (Area Labtek / CAS) */
    { -6891250L, 107612650L }, /* 8. Sisi Timur Tengah (Area SR / Seni Rupa - Jl. Skanda) */
    { -6892650L, 107612500L }, /* 9. Sudut Tenggara (Dekat Masjid Salman / Gelap Nyawang Timur) */
    { -6892910L, 107611850L }, /* 10. Batas Selatan Timur (kalibrasi GPS lapangan) */
    { -6892950L, 107611100L }  /* 11. Batas Selatan Tengah (kalibrasi GPS lapangan) */
};

//Membaca 1 titik poligon ke struct lokal
static inline void geo_poly_get_point(uint8_t idx, GeoPolyPoint *out_pt) {
    if (out_pt == 0 || idx >= GEO_GANESHA_POINT_COUNT) {
        return;
    }
    out_pt->lat_e6 = (int32_t)pgm_read_dword(&GEO_GANESHA_POLY[idx].lat_e6);
    out_pt->lon_e6 = (int32_t)pgm_read_dword(&GEO_GANESHA_POLY[idx].lon_e6);
}

#endif