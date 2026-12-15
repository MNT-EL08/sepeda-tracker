/*
 * plot_export.c - Implementasi generator grafik SVG mandiri dan skrip gnuplot.
 */
#include "plot_export.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

#define SVG_WIDTH_PX        920.0
#define SVG_HEIGHT_PX       680.0
#define SVG_MARGIN_LEFT     80.0
#define SVG_MARGIN_RIGHT    250.0
#define SVG_MARGIN_TOP      60.0
#define SVG_MARGIN_BOTTOM   70.0

typedef struct {
    double min_x;
    double max_x;
    double min_y;
    double max_y;
    uint8_t valid;
} PlotBounds;

typedef struct {
    double min_x;
    double max_y;
    double scale;      /* piksel per meter (sama untuk X dan Y agar tidak distorsi) */
    double plot_x0;
    double plot_y0;
    double plot_w;
    double plot_h;
} PlotViewport;

/* ---- Helper Internal (semua bertipe void sesuai aturan tugas) ----- */

static void deg_or_e6_to_e6(double val, int32_t *out_e6) {
    double scaled;
    if (out_e6 == NULL) {
        return;
    }
    /* Koordinat derajat bumi berada di [-180, 180], sedangkan mikro-derajat
     * untuk wilayah Indonesia bernilai jutaan (~ -6891500, 107610700). */
    if (fabs(val) <= 180.0) {
        scaled = val * 1000000.0;
    } else {
        scaled = val;
    }

    if (scaled >= 0.0) {
        *out_e6 = (int32_t)(scaled + 0.5);
    } else {
        *out_e6 = (int32_t)(scaled - 0.5);
    }
}

static void parse_poly_pair(const char *line,
                            int32_t *lat_e6,
                            int32_t *lon_e6,
                            uint8_t *ok) {
    const char *p = line;
    char *end1 = NULL;
    char *end2 = NULL;
    double v1;
    double v2;

    if (ok != NULL) {
        *ok = 0u;
    }
    if (line == NULL || lat_e6 == NULL || lon_e6 == NULL) {
        return;
    }

    while (*p == ' ' || *p == '\t') {
        p++;
    }
    if (*p == '\0' || *p == '\r' || *p == '\n' || *p == '#') {
        return;
    }

    v1 = strtod(p, &end1);
    if (end1 == p) {
        return; /* header teks seperti "lat,lon" */
    }

    while (*end1 == ' ' || *end1 == '\t' || *end1 == ',' || *end1 == ';') {
        end1++;
    }

    v2 = strtod(end1, &end2);
    if (end2 == end1) {
        return;
    }

    deg_or_e6_to_e6(v1, lat_e6);
    deg_or_e6_to_e6(v2, lon_e6);

    if (ok != NULL) {
        *ok = 1u;
    }
}

/* Proyeksi lokal ke bidang datar (meter timur & utara dari GEO_REF) */
static void e6_to_local_m(int32_t lat_e6,
                          int32_t lon_e6,
                          double *x_east_m,
                          double *y_north_m) {
    const double m_per_e6_lat = (double)GEO_MM_PER_E6_LAT / 1000.0;
    const double m_per_e6_lon = (double)GEO_MM_PER_E6_LON / 1000.0;

    if (x_east_m != NULL) {
        *x_east_m = (double)(lon_e6 - GEO_REF_LON_E6) * m_per_e6_lon;
    }
    if (y_north_m != NULL) {
        *y_north_m = (double)(lat_e6 - GEO_REF_LAT_E6) * m_per_e6_lat;
    }
}

static void update_bounds(double x, double y, PlotBounds *b) {
    if (b == NULL) {
        return;
    }
    if (b->valid == 0u) {
        b->min_x = x;
        b->max_x = x;
        b->min_y = y;
        b->max_y = y;
        b->valid = 1u;
        return;
    }
    if (x < b->min_x) { b->min_x = x; }
    if (x > b->max_x) { b->max_x = x; }
    if (y < b->min_y) { b->min_y = y; }
    if (y > b->max_y) { b->max_y = y; }
}

static void compute_viewport(const PlotBounds *b, PlotViewport *vp) {
    double span_x;
    double span_y;
    double pad_x;
    double pad_y;
    double x0;
    double x1;
    double y0;
    double y1;
    double scale_x;
    double scale_y;

    vp->plot_x0 = SVG_MARGIN_LEFT;
    vp->plot_y0 = SVG_MARGIN_TOP;
    vp->plot_w  = SVG_WIDTH_PX - SVG_MARGIN_LEFT - SVG_MARGIN_RIGHT;
    vp->plot_h  = SVG_HEIGHT_PX - SVG_MARGIN_TOP - SVG_MARGIN_BOTTOM;

    if (b == NULL || b->valid == 0u) {
        x0 = -100.0;
        x1 = 100.0;
        y0 = -100.0;
        y1 = 100.0;
    } else {
        span_x = b->max_x - b->min_x;
        span_y = b->max_y - b->min_y;
        if (span_x < 20.0) { span_x = 20.0; }
        if (span_y < 20.0) { span_y = 20.0; }
        pad_x = span_x * 0.12;
        pad_y = span_y * 0.12;
        x0 = b->min_x - pad_x;
        x1 = b->max_x + pad_x;
        y0 = b->min_y - pad_y;
        y1 = b->max_y + pad_y;
    }

    scale_x = vp->plot_w / (x1 - x0);
    scale_y = vp->plot_h / (y1 - y0);
    vp->scale = (scale_x < scale_y) ? scale_x : scale_y;

    /* Pusatkan area gambar di dalam kotak plot */
    {
        double used_w = (x1 - x0) * vp->scale;
        double used_h = (y1 - y0) * vp->scale;
        double extra_x = (vp->plot_w - used_w) * 0.5;
        double extra_y = (vp->plot_h - used_h) * 0.5;

        vp->min_x = x0 - (extra_x / vp->scale);
        vp->max_y = y1 + (extra_y / vp->scale);
    }
}

static void world_to_svg(double x,
                         double y,
                         const PlotViewport *vp,
                         double *sx,
                         double *sy) {
    if (sx != NULL) {
        *sx = vp->plot_x0 + ((x - vp->min_x) * vp->scale);
    }
    if (sy != NULL) {
        *sy = vp->plot_y0 + ((vp->max_y - y) * vp->scale);
    }
}

/* ---- API Publik --------------------------------------------------- */

void plot_poly_init_default(PlotPolygon *poly) {
    if (poly == NULL) {
        return;
    }
    memset(poly, 0, sizeof(*poly));

    /* Kotak batas awal di sekitar GEO_REF_LAT_E6 / GEO_REF_LON_E6
     * (selaras dengan batas selatan 60 m pada mode stub main_tracker.c) */
    poly->lat_e6[0] = GEO_REF_LAT_E6 + 540L;
    poly->lon_e6[0] = GEO_REF_LON_E6 - 545L;

    poly->lat_e6[1] = GEO_REF_LAT_E6 + 540L;
    poly->lon_e6[1] = GEO_REF_LON_E6 + 545L;

    poly->lat_e6[2] = GEO_REF_LAT_E6 - 540L;
    poly->lon_e6[2] = GEO_REF_LON_E6 + 545L;

    poly->lat_e6[3] = GEO_REF_LAT_E6 - 540L;
    poly->lon_e6[3] = GEO_REF_LON_E6 - 545L;

    poly->count      = 4u;
    poly->is_default = 1u;
}

void plot_poly_load_file(const char *path, PlotPolygon *poly, uint8_t *ok) {
    FILE *fp = NULL;
    char line[128];
    uint8_t idx = 0u;

    if (ok != NULL) {
        *ok = 0u;
    }
    if (poly == NULL) {
        return;
    }

    plot_poly_init_default(poly);

    if (path == NULL) {
        return;
    }

    fp = fopen(path, "rb");
    if (fp == NULL) {
        return;
    }

    while (fgets(line, (int)sizeof(line), fp) != NULL &&
           idx < (uint8_t)POLY_MAX_POINTS) {
        int32_t lat = 0;
        int32_t lon = 0;
        uint8_t parsed = 0u;

        parse_poly_pair(line, &lat, &lon, &parsed);
        if (parsed != 0u) {
            poly->lat_e6[idx] = lat;
            poly->lon_e6[idx] = lon;
            idx++;
        }
    }

    fclose(fp);

    if (idx >= 3u) {
        poly->count      = idx;
        poly->is_default = 0u;
        if (ok != NULL) {
            *ok = 1u;
        }
    } else {
        /* Polygon minimal butuh 3 titik; kembalikan ke default */
        plot_poly_init_default(poly);
    }
}

void plot_export_svg(const char *svg_path,
                     const LogDataset *ds,
                     const LogStatsSummary *stats,
                     const PlotPolygon *poly,
                     uint8_t *ok) {
    FILE *fp = NULL;
    PlotPolygon active_poly;
    PlotBounds bounds;
    PlotViewport vp;
    uint32_t i;
    uint8_t p_idx;
    uint8_t has_first = 0u;
    uint8_t has_last = 0u;
    double first_sx = 0.0, first_sy = 0.0;
    double last_sx = 0.0, last_sy = 0.0;

    if (ok != NULL) {
        *ok = 0u;
    }
    if (svg_path == NULL || ds == NULL) {
        return;
    }

    if (poly != NULL && poly->count >= 3u) {
        active_poly = *poly;
    } else {
        plot_poly_init_default(&active_poly);
    }

    memset(&bounds, 0, sizeof(bounds));

    /* 1. Hitung bounding box gabungan dari polygon + seluruh titik fix valid */
    for (p_idx = 0u; p_idx < active_poly.count; p_idx++) {
        double px = 0.0, py = 0.0;
        e6_to_local_m(active_poly.lat_e6[p_idx], active_poly.lon_e6[p_idx], &px, &py);
        update_bounds(px, py, &bounds);
    }

    for (i = 0u; i < ds->count; i++) {
        const LogRecord *r = &ds->records[i];
        if (r->fix > 0u) {
            double rx = 0.0, ry = 0.0;
            double fx = 0.0, fy = 0.0;
            e6_to_local_m(r->lat_raw_e6, r->lon_raw_e6, &rx, &ry);
            e6_to_local_m(r->lat_filt_e6, r->lon_filt_e6, &fx, &fy);
            update_bounds(rx, ry, &bounds);
            update_bounds(fx, fy, &bounds);
        }
    }

    compute_viewport(&bounds, &vp);

    fp = fopen(svg_path, "wb");
    if (fp == NULL) {
        return;
    }

    /* 2. Header & latar belakang SVG */
    fprintf(fp, "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n");
    fprintf(fp, "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"%.0f\" height=\"%.0f\" "
                "viewBox=\"0 0 %.0f %.0f\">\n",
            SVG_WIDTH_PX, SVG_HEIGHT_PX, SVG_WIDTH_PX, SVG_HEIGHT_PX);
    fprintf(fp, "<style>\n"
                "  text { font-family: Arial, Helvetica, sans-serif; fill: #1f2937; }\n"
                "  .title { font-size: 17px; font-weight: bold; }\n"
                "  .sub { font-size: 12px; fill: #4b5563; }\n"
                "  .axis { font-size: 11px; fill: #6b7280; }\n"
                "  .leg { font-size: 12px; }\n"
                "  .stat { font-size: 11px; fill: #374151; }\n"
                "</style>\n");
    fprintf(fp, "<rect x=\"0\" y=\"0\" width=\"%.0f\" height=\"%.0f\" fill=\"#ffffff\"/>\n",
            SVG_WIDTH_PX, SVG_HEIGHT_PX);

    /* Judul grafik */
    fprintf(fp, "<text x=\"%.1f\" y=\"28\" class=\"title\">"
                "Plot Spatial Position Tracker Sepeda Kampus</text>\n", vp.plot_x0);
    fprintf(fp, "<text x=\"%.1f\" y=\"46\" class=\"sub\">"
                "Proyeksi Lokal (meter dari titik referensi ITB Ganesha: %.5f, %.5f)</text>\n",
            vp.plot_x0,
            (double)GEO_REF_LAT_E6 / 1e6,
            (double)GEO_REF_LON_E6 / 1e6);

    /* Kotak area plot & grid 5x5 */
    fprintf(fp, "<rect x=\"%.1f\" y=\"%.1f\" width=\"%.1f\" height=\"%.1f\" "
                "fill=\"#f9fafb\" stroke=\"#9ca3af\" stroke-width=\"1.2\"/>\n",
            vp.plot_x0, vp.plot_y0, vp.plot_w, vp.plot_h);

    {
        uint8_t g;
        for (g = 0u; g <= 5u; g++) {
            double frac = (double)g / 5.0;
            double gx = vp.plot_x0 + frac * vp.plot_w;
            double gy = vp.plot_y0 + frac * vp.plot_h;
            double wx = vp.min_x + (frac * vp.plot_w) / vp.scale;
            double wy = vp.max_y - (frac * vp.plot_h) / vp.scale;

            if (g > 0u && g < 5u) {
                fprintf(fp, "<line x1=\"%.1f\" y1=\"%.1f\" x2=\"%.1f\" y2=\"%.1f\" "
                            "stroke=\"#e5e7eb\" stroke-width=\"1\"/>\n",
                        gx, vp.plot_y0, gx, vp.plot_y0 + vp.plot_h);
                fprintf(fp, "<line x1=\"%.1f\" y1=\"%.1f\" x2=\"%.1f\" y2=\"%.1f\" "
                            "stroke=\"#e5e7eb\" stroke-width=\"1\"/>\n",
                        vp.plot_x0, gy, vp.plot_x0 + vp.plot_w, gy);
            }

            fprintf(fp, "<text x=\"%.1f\" y=\"%.1f\" text-anchor=\"middle\" class=\"axis\">%.0f m</text>\n",
                    gx, vp.plot_y0 + vp.plot_h + 18.0, wx);
            fprintf(fp, "<text x=\"%.1f\" y=\"%.1f\" text-anchor=\"end\" class=\"axis\">%.0f m</text>\n",
                    vp.plot_x0 - 8.0, gy + 4.0, wy);
        }
    }

    fprintf(fp, "<text x=\"%.1f\" y=\"%.1f\" text-anchor=\"middle\" class=\"axis\">"
                "Offset Timur-Barat (meter)</text>\n",
            vp.plot_x0 + (vp.plot_w * 0.5), vp.plot_y0 + vp.plot_h + 42.0);
    fprintf(fp, "<text x=\"22\" y=\"%.1f\" text-anchor=\"middle\" class=\"axis\" "
                "transform=\"rotate(-90 22 %.1f)\">Offset Utara-Selatan (meter)</text>\n",
            vp.plot_y0 + (vp.plot_h * 0.5), vp.plot_y0 + (vp.plot_h * 0.5));

    /* 3. Gambar Polygon Batas Kampus */
    fprintf(fp, "<polygon points=\"");
    for (p_idx = 0u; p_idx < active_poly.count; p_idx++) {
        double wx = 0.0, wy = 0.0, sx = 0.0, sy = 0.0;
        e6_to_local_m(active_poly.lat_e6[p_idx], active_poly.lon_e6[p_idx], &wx, &wy);
        world_to_svg(wx, wy, &vp, &sx, &sy);
        fprintf(fp, "%.2f,%.2f ", sx, sy);
    }
    fprintf(fp, "\" fill=\"#10b981\" fill-opacity=\"0.12\" "
                "stroke=\"#059669\" stroke-width=\"2.2\" stroke-dasharray=\"6,3\"/>\n");

    for (p_idx = 0u; p_idx < active_poly.count; p_idx++) {
        double wx = 0.0, wy = 0.0, sx = 0.0, sy = 0.0;
        e6_to_local_m(active_poly.lat_e6[p_idx], active_poly.lon_e6[p_idx], &wx, &wy);
        world_to_svg(wx, wy, &vp, &sx, &sy);
        fprintf(fp, "<circle cx=\"%.2f\" cy=\"%.2f\" r=\"3.5\" fill=\"#059669\"/>\n", sx, sy);
    }

    /* 4. Lintasan GPS Mentah (Raw) */
    fprintf(fp, "<polyline fill=\"none\" stroke=\"#f97316\" stroke-width=\"1.2\" "
                "stroke-opacity=\"0.65\" points=\"");
    for (i = 0u; i < ds->count; i++) {
        const LogRecord *r = &ds->records[i];
        if (r->fix > 0u) {
            double wx = 0.0, wy = 0.0, sx = 0.0, sy = 0.0;
            e6_to_local_m(r->lat_raw_e6, r->lon_raw_e6, &wx, &wy);
            world_to_svg(wx, wy, &vp, &sx, &sy);
            fprintf(fp, "%.2f,%.2f ", sx, sy);
        }
    }
    fprintf(fp, "\"/>\n");

    for (i = 0u; i < ds->count; i++) {
        const LogRecord *r = &ds->records[i];
        if (r->fix > 0u) {
            double wx = 0.0, wy = 0.0, sx = 0.0, sy = 0.0;
            e6_to_local_m(r->lat_raw_e6, r->lon_raw_e6, &wx, &wy);
            world_to_svg(wx, wy, &vp, &sx, &sy);
            fprintf(fp, "<circle cx=\"%.2f\" cy=\"%.2f\" r=\"2.0\" fill=\"#fb923c\" fill-opacity=\"0.7\"/>\n",
                    sx, sy);
        }
    }

    /* 5. Lintasan GPS Terfilter (Filtered) */
    fprintf(fp, "<polyline fill=\"none\" stroke=\"#2563eb\" stroke-width=\"2.4\" points=\"");
    for (i = 0u; i < ds->count; i++) {
        const LogRecord *r = &ds->records[i];
        if (r->fix > 0u) {
            double wx = 0.0, wy = 0.0, sx = 0.0, sy = 0.0;
            e6_to_local_m(r->lat_filt_e6, r->lon_filt_e6, &wx, &wy);
            world_to_svg(wx, wy, &vp, &sx, &sy);
            fprintf(fp, "%.2f,%.2f ", sx, sy);

            if (has_first == 0u) {
                first_sx = sx;
                first_sy = sy;
                has_first = 1u;
            }
            last_sx = sx;
            last_sy = sy;
            has_last = 1u;
        }
    }
    fprintf(fp, "\"/>\n");

    /* 6. Titik Warning, Emergency, Start, & End */
    for (i = 0u; i < ds->count; i++) {
        const LogRecord *r = &ds->records[i];
        if (r->fix > 0u) {
            double wx = 0.0, wy = 0.0, sx = 0.0, sy = 0.0;
            e6_to_local_m(r->lat_filt_e6, r->lon_filt_e6, &wx, &wy);
            world_to_svg(wx, wy, &vp, &sx, &sy);

            if (r->emergency != 0u) {
                fprintf(fp, "<circle cx=\"%.2f\" cy=\"%.2f\" r=\"6.5\" fill=\"none\" "
                            "stroke=\"#dc2626\" stroke-width=\"1.6\"/>\n", sx, sy);
                fprintf(fp, "<circle cx=\"%.2f\" cy=\"%.2f\" r=\"3.5\" fill=\"#dc2626\"/>\n", sx, sy);
            } else if (r->warning != 0u) {
                fprintf(fp, "<polygon points=\"%.2f,%.2f %.2f,%.2f %.2f,%.2f\" "
                            "fill=\"#eab308\" stroke=\"#854d0e\" stroke-width=\"1\"/>\n",
                        sx, sy - 5.5, sx - 4.8, sy + 4.0, sx + 4.8, sy + 4.0);
            } else {
                fprintf(fp, "<circle cx=\"%.2f\" cy=\"%.2f\" r=\"2.3\" fill=\"#1d4ed8\"/>\n", sx, sy);
            }
        }
    }

    if (has_first != 0u) {
        fprintf(fp, "<circle cx=\"%.2f\" cy=\"%.2f\" r=\"5.5\" fill=\"#16a34a\" "
                    "stroke=\"#ffffff\" stroke-width=\"1.5\"/>\n", first_sx, first_sy);
        fprintf(fp, "<text x=\"%.2f\" y=\"%.2f\" class=\"axis\" font-weight=\"bold\">START</text>\n",
                first_sx + 8.0, first_sy + 4.0);
    }
    if (has_last != 0u) {
        fprintf(fp, "<rect x=\"%.2f\" y=\"%.2f\" width=\"10\" height=\"10\" fill=\"#111827\" "
                    "stroke=\"#ffffff\" stroke-width=\"1.5\"/>\n",
                last_sx - 5.0, last_sy - 5.0);
        fprintf(fp, "<text x=\"%.2f\" y=\"%.2f\" class=\"axis\" font-weight=\"bold\">END</text>\n",
                last_sx + 8.0, last_sy + 4.0);
    }

    /* 7. Panel Legenda & Ringkasan Statistik di Sisi Kanan */
    {
        double lx = vp.plot_x0 + vp.plot_w + 18.0;
        double ly = vp.plot_y0 + 18.0;

        fprintf(fp, "<rect x=\"%.1f\" y=\"%.1f\" width=\"218\" height=\"%.1f\" "
                    "rx=\"6\" fill=\"#f9fafb\" stroke=\"#d1d5db\" stroke-width=\"1\"/>\n",
                lx - 8.0, vp.plot_y0, vp.plot_h);

        fprintf(fp, "<text x=\"%.1f\" y=\"%.1f\" class=\"leg\" font-weight=\"bold\">Legenda</text>\n",
                lx, ly);
        ly += 22.0;

        fprintf(fp, "<line x1=\"%.1f\" y1=\"%.1f\" x2=\"%.1f\" y2=\"%.1f\" "
                    "stroke=\"#059669\" stroke-width=\"2.2\" stroke-dasharray=\"5,2\"/>\n",
                lx, ly - 4.0, lx + 22.0, ly - 4.0);
        fprintf(fp, "<text x=\"%.1f\" y=\"%.1f\" class=\"leg\">Batas Polygon%s</text>\n",
                lx + 28.0, ly, (active_poly.is_default != 0u) ? " (default)" : "");
        ly += 22.0;

        fprintf(fp, "<line x1=\"%.1f\" y1=\"%.1f\" x2=\"%.1f\" y2=\"%.1f\" "
                    "stroke=\"#f97316\" stroke-width=\"1.5\"/>\n",
                lx, ly - 4.0, lx + 22.0, ly - 4.0);
        fprintf(fp, "<text x=\"%.1f\" y=\"%.1f\" class=\"leg\">Lintasan Mentah (Raw)</text>\n",
                lx + 28.0, ly);
        ly += 22.0;

        fprintf(fp, "<line x1=\"%.1f\" y1=\"%.1f\" x2=\"%.1f\" y2=\"%.1f\" "
                    "stroke=\"#2563eb\" stroke-width=\"2.4\"/>\n",
                lx, ly - 4.0, lx + 22.0, ly - 4.0);
        fprintf(fp, "<text x=\"%.1f\" y=\"%.1f\" class=\"leg\">Lintasan Terfilter</text>\n",
                lx + 28.0, ly);
        ly += 22.0;

        fprintf(fp, "<circle cx=\"%.1f\" cy=\"%.1f\" r=\"5\" fill=\"#16a34a\"/>\n",
                lx + 11.0, ly - 4.0);
        fprintf(fp, "<text x=\"%.1f\" y=\"%.1f\" class=\"leg\">Titik Mulai (Start)</text>\n",
                lx + 28.0, ly);
        ly += 22.0;

        fprintf(fp, "<rect x=\"%.1f\" y=\"%.1f\" width=\"9\" height=\"9\" fill=\"#111827\"/>\n",
                lx + 6.5, ly - 8.5);
        fprintf(fp, "<text x=\"%.1f\" y=\"%.1f\" class=\"leg\">Titik Akhir (End)</text>\n",
                lx + 28.0, ly);
        ly += 22.0;

        fprintf(fp, "<polygon points=\"%.1f,%.1f %.1f,%.1f %.1f,%.1f\" "
                    "fill=\"#eab308\" stroke=\"#854d0e\" stroke-width=\"1\"/>\n",
                lx + 11.0, ly - 9.5, lx + 6.0, ly + 0.5, lx + 16.0, ly + 0.5);
        fprintf(fp, "<text x=\"%.1f\" y=\"%.1f\" class=\"leg\">Status WARNING</text>\n",
                lx + 28.0, ly);
        ly += 22.0;

        fprintf(fp, "<circle cx=\"%.1f\" cy=\"%.1f\" r=\"6\" fill=\"none\" stroke=\"#dc2626\" stroke-width=\"1.5\"/>\n",
                lx + 11.0, ly - 4.0);
        fprintf(fp, "<circle cx=\"%.1f\" cy=\"%.1f\" r=\"3\" fill=\"#dc2626\"/>\n",
                lx + 11.0, ly - 4.0);
        fprintf(fp, "<text x=\"%.1f\" y=\"%.1f\" class=\"leg\">Status EMERGENCY</text>\n",
                lx + 28.0, ly);

        if (stats != NULL) {
            ly += 34.0;
            fprintf(fp, "<line x1=\"%.1f\" y1=\"%.1f\" x2=\"%.1f\" y2=\"%.1f\" stroke=\"#d1d5db\"/>\n",
                    lx, ly - 14.0, lx + 200.0, ly - 14.0);
            fprintf(fp, "<text x=\"%.1f\" y=\"%.1f\" class=\"leg\" font-weight=\"bold\">Ringkasan Evaluasi</text>\n",
                    lx, ly);
            ly += 20.0;
            fprintf(fp, "<text x=\"%.1f\" y=\"%.1f\" class=\"stat\">Record valid: %lu / %lu</text>\n",
                    lx, ly,
                    (unsigned long)stats->valid_fix_records,
                    (unsigned long)stats->total_records);
            ly += 18.0;
            fprintf(fp, "<text x=\"%.1f\" y=\"%.1f\" class=\"stat\">CEP50 Raw : %.2f m</text>\n",
                    lx, ly, stats->raw_spread.cep50_m);
            ly += 18.0;
            fprintf(fp, "<text x=\"%.1f\" y=\"%.1f\" class=\"stat\">CEP50 Filt: %.2f m</text>\n",
                    lx, ly, stats->filt_spread.cep50_m);
            ly += 18.0;
            fprintf(fp, "<text x=\"%.1f\" y=\"%.1f\" class=\"stat\">CEP95 Raw : %.2f m</text>\n",
                    lx, ly, stats->raw_spread.cep95_m);
            ly += 18.0;
            fprintf(fp, "<text x=\"%.1f\" y=\"%.1f\" class=\"stat\">CEP95 Filt: %.2f m</text>\n",
                    lx, ly, stats->filt_spread.cep95_m);
            ly += 18.0;
            fprintf(fp, "<text x=\"%.1f\" y=\"%.1f\" class=\"stat\">Warning   : %lu epoch</text>\n",
                    lx, ly, (unsigned long)stats->warning_epochs);
            ly += 18.0;
            fprintf(fp, "<text x=\"%.1f\" y=\"%.1f\" class=\"stat\">Emergency : %lu epoch</text>\n",
                    lx, ly, (unsigned long)stats->emergency_epochs);
        }
    }

    fprintf(fp, "</svg>\n");
    fclose(fp);

    if (ok != NULL) {
        *ok = 1u;
    }
}

void plot_export_gnuplot(const char *gp_path,
                         const char *dat_prefix,
                         const LogDataset *ds,
                         const PlotPolygon *poly,
                         uint8_t *ok) {
    char poly_dat[256];
    char track_dat[256];
    FILE *fp_poly = NULL;
    FILE *fp_trk = NULL;
    FILE *fp_gp = NULL;
    PlotPolygon active_poly;
    uint8_t p_idx;
    uint32_t i;

    if (ok != NULL) {
        *ok = 0u;
    }
    if (gp_path == NULL || dat_prefix == NULL || ds == NULL) {
        return;
    }

    if (poly != NULL && poly->count >= 3u) {
        active_poly = *poly;
    } else {
        plot_poly_init_default(&active_poly);
    }

    snprintf(poly_dat, sizeof(poly_dat), "%s_poly.dat", dat_prefix);
    snprintf(track_dat, sizeof(track_dat), "%s_track.dat", dat_prefix);

    fp_poly = fopen(poly_dat, "wb");
    fp_trk  = fopen(track_dat, "wb");
    fp_gp   = fopen(gp_path, "wb");

    if (fp_poly == NULL || fp_trk == NULL || fp_gp == NULL) {
        if (fp_poly != NULL) { fclose(fp_poly); }
        if (fp_trk  != NULL) { fclose(fp_trk); }
        if (fp_gp   != NULL) { fclose(fp_gp); }
        return;
    }

    /* Tulis titik polygon tertutup */
    fprintf(fp_poly, "# x_east_m y_north_m lat_deg lon_deg\n");
    for (p_idx = 0u; p_idx <= active_poly.count; p_idx++) {
        uint8_t k = (p_idx == active_poly.count) ? 0u : p_idx;
        double mx = 0.0, my = 0.0;
        e6_to_local_m(active_poly.lat_e6[k], active_poly.lon_e6[k], &mx, &my);
        fprintf(fp_poly, "%.3f %.3f %.6f %.6f\n",
                mx, my,
                (double)active_poly.lat_e6[k] / 1e6,
                (double)active_poly.lon_e6[k] / 1e6);
    }
    fclose(fp_poly);

    /* Tulis lintasan mentah & terfilter */
    fprintf(fp_trk, "# t_sec raw_x raw_y filt_x filt_y warning emergency\n");
    for (i = 0u; i < ds->count; i++) {
        const LogRecord *r = &ds->records[i];
        if (r->fix > 0u) {
            double rx = 0.0, ry = 0.0, fx = 0.0, fy = 0.0;
            e6_to_local_m(r->lat_raw_e6, r->lon_raw_e6, &rx, &ry);
            e6_to_local_m(r->lat_filt_e6, r->lon_filt_e6, &fx, &fy);
            fprintf(fp_trk, "%lu %.3f %.3f %.3f %.3f %u %u\n",
                    (unsigned long)r->t_sec, rx, ry, fx, fy,
                    (unsigned)r->warning, (unsigned)r->emergency);
        }
    }
    fclose(fp_trk);

    /* Tulis skrip gnuplot siap jalan */
    fprintf(fp_gp,
            "set terminal pngcairo size 1000,750 enhanced font 'Arial,11'\n"
            "set output '%s.png'\n"
            "set title 'Lintasan Position Tracker Sepeda Kampus (Mentah vs Terfilter)'\n"
            "set xlabel 'Offset Timur-Barat (meter)'\n"
            "set ylabel 'Offset Utara-Selatan (meter)'\n"
            "set size ratio -1\n"
            "set grid\n"
            "set key outside right top\n"
            "plot '%s' using 1:2 with lines lw 2 lc rgb '#059669' title 'Batas Polygon', \\\n"
            "     '%s' using 2:3 with linespoints pt 7 ps 0.6 lc rgb '#f97316' title 'Mentah (Raw)', \\\n"
            "     '%s' using 4:5 with linespoints pt 7 ps 0.8 lw 2 lc rgb '#2563eb' title 'Terfilter', \\\n"
            "     '%s' using ($6==1 ? $4 : 1/0):5 with points pt 9 ps 1.4 lc rgb '#eab308' title 'Warning', \\\n"
            "     '%s' using ($7==1 ? $4 : 1/0):5 with points pt 5 ps 1.4 lc rgb '#dc2626' title 'Emergency'\n",
            dat_prefix, poly_dat, track_dat, track_dat, track_dat, track_dat);
    fclose(fp_gp);

    if (ok != NULL) {
        *ok = 1u;
    }
}