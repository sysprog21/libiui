/*
 * Fuzz harness for the software rasterizer (ports/port-sw.h)
 *
 * The first input byte selects one of three kinds of input:
 *
 *   geometry  Float geometry, int clips and bands for the iui_raster_*
 *             primitives on a small framebuffer: huge, negative, NaN and
 *             infinite values, rows with padding, ARGB8888 and RGB565, a full
 *             screen or one band of it.
 *   surface   The iui_sw_* callbacks the presenting ports install: the uint16_t
 *             clip entry point and the float callbacks, through a HiDPI scale.
 *   layout    Invalid framebuffer layouts (zero size, bad stride, overflow, a
 *             NULL or misaligned buffer): setup must reject each one and leave
 *             the context alone, and accept exactly the layouts that are valid.
 *
 * Oracle. The framebuffer is allocated to its exact size, so AddressSanitizer
 * sees any access past it; UBSan sees the float-to-int conversions and integer
 * overflows. Beyond that, after every call every byte outside the clip
 * rectangle (and every byte of row padding) is what it was before the call, and
 * the clip rectangle stays inside the band. A call that moves the band or sets
 * the clip leaves every byte as it was, and a clear writes pixels only. A call
 * that does not return within the per-input timeout is a finding too (make fuzz
 * passes -timeout=2).
 */

#include <stdio.h>
#include <stdlib.h>

#include "fuzz-input.h"
#include "port-sw.h"

#define SCREEN_W 64
#define SCREEN_H 48
#define MAX_OPS 24
#define PAD_BYTE 0xA5

static void fail(const char *what)
{
    fprintf(stderr, "fuzz-raster: %s\n", what);
    abort();
}

/* The clip rectangle must lie inside the band of the context */
static void check_clip(const iui_raster_ctx_t *r)
{
    if (r->clip_min_x < 0 || r->clip_max_x > r->width ||
        r->clip_min_x > r->clip_max_x || r->clip_min_y < r->band_y0 ||
        r->clip_max_y > iui_raster_band_end(r) || r->clip_min_y > r->clip_max_y)
        fail("clip rectangle outside the band");
}

/* Every byte of the storage that is not a pixel inside @a box (columns [x0,
 * x1), screen rows [y0, y1)) is unchanged since @a before
 */
static void check_outside(const iui_raster_ctx_t *r,
                          const uint8_t *before,
                          int x0,
                          int y0,
                          int x1,
                          int y1)
{
    size_t px = iui_pixel_bytes(r->pixel_format);
    size_t stride = r->stride_bytes;
    const uint8_t *now = r->framebuffer;
    for (int row = 0; row < r->rows; row++) {
        int y = r->band_y0 + row;
        for (size_t off = 0; off < stride; off++) {
            size_t col = off / px;
            bool inside = col < (size_t) r->width && (int) col >= x0 &&
                          (int) col < x1 && y >= y0 && y < y1;
            if (!inside &&
                now[row * stride + off] != before[row * stride + off])
                fail("a pixel outside the clip, or row padding, was written");
        }
    }
}

/* One primitive of the context, arguments from the input */
static void raster_op(iui_raster_ctx_t *r, fz_in *in)
{
    uint8_t op = fz_u8(in) % 15;
    uint32_t color = fz_u32(in);
    switch (op) {
    case 0: {
        float x = fz_float(in), y = fz_float(in), w = fz_float(in),
              h = fz_float(in), radius = fz_float(in);
        iui_raster_rounded_rect(r, x, y, w, h, radius, color);
        break;
    }
    case 1: {
        float x0 = fz_float(in), y0 = fz_float(in), x1 = fz_float(in),
              y1 = fz_float(in), width = fz_float(in);
        iui_raster_line(r, x0, y0, x1, y1, width, color);
        break;
    }
    case 2: {
        float cx = fz_float(in), cy = fz_float(in), radius = fz_float(in);
        iui_raster_circle_fill(r, cx, cy, radius, color);
        break;
    }
    case 3: {
        float cx = fz_float(in), cy = fz_float(in), radius = fz_float(in),
              width = fz_float(in);
        iui_raster_circle_stroke(r, cx, cy, radius, width, color);
        break;
    }
    case 4: {
        float cx = fz_float(in), cy = fz_float(in), radius = fz_float(in),
              a0 = fz_float(in), a1 = fz_float(in), width = fz_float(in);
        iui_raster_arc(r, cx, cy, radius, a0, a1, width, color);
        break;
    }
    case 5: {
        float x0 = fz_float(in), y0 = fz_float(in), x1 = fz_float(in),
              y1 = fz_float(in), radius = fz_float(in);
        iui_raster_capsule(r, x0, y0, x1, y1, radius, color);
        break;
    }
    case 6: {
        iui_path_state_t *p = calloc(1, sizeof(*p));
        if (!p)
            abort();
        iui_path_init(p);
        int n = 2 + fz_u8(in) % 8;
        for (int i = 0; i < n; i++) {
            float x = fz_float(in), y = fz_float(in);
            switch (fz_u8(in) % 3) {
            case 0:
                iui_path_move_to(p, x, y);
                break;
            case 1:
                iui_path_line_to(p, x, y);
                break;
            default:
                iui_path_curve_to(p, x, y, fz_float(in), fz_float(in),
                                  fz_float(in), fz_float(in));
            }
        }
        iui_raster_path_stroke(r, p, fz_float(in), color);
        free(p);
        break;
    }
    case 7: {
        int x = fz_int(in), y = fz_int(in), w = fz_int(in), h = fz_int(in);
        iui_raster_fill_rect(r, x, y, w, h, color);
        break;
    }
    case 8: {
        int x0 = fz_int(in), x1 = fz_int(in), y = fz_int(in);
        iui_raster_hline(r, x0, x1, y, color);
        break;
    }
    case 9: {
        int x = fz_int(in), y = fz_int(in);
        iui_raster_pixel(r, x, y, color);
        break;
    }
    case 10: {
        int x = fz_int(in), y = fz_int(in);
        iui_raster_pixel_aa(r, x, y, color, fz_float(in));
        break;
    }
    case 11: {
        int a = fz_int(in), b = fz_int(in), c = fz_int(in), d = fz_int(in);
        iui_raster_set_clip(r, a, b, c, d);
        break;
    }
    case 12:
        iui_raster_reset_clip(r);
        break;
    case 13: {
        int y0 = fz_int(in), rows = fz_int(in);
        iui_raster_ctx_set_band(r, y0, rows);
        break;
    }
    default:
        iui_raster_clear(r, color);
    }
}

/* The op about to be read: the fz_u8() that picks it is the next byte */
static int next_op(const fz_in *in)
{
    return fz_left(in) > 0 ? in->p[0] % 15 : -1;
}

static void run_geometry(fz_in *in)
{
    uint8_t cfg = fz_u8(in);
    iui_pixel_format_t format = cfg & 1 ? IUI_PIXEL_RGB565 : IUI_PIXEL_ARGB8888;
    size_t px = iui_pixel_bytes(format);
    int w = 1 + fz_u8(in) % SCREEN_W;
    int screen_h = 1 + fz_u8(in) % SCREEN_H;
    int rows = cfg & 2 ? 1 + fz_u8(in) % screen_h : screen_h;
    size_t stride = ((size_t) w + (cfg >> 2) % 4) * px;

    uint8_t *fb = malloc(stride * (size_t) rows);
    if (!fb)
        abort();
    memset(fb, PAD_BYTE, stride * (size_t) rows);

    iui_raster_ctx_t r;
    if (!iui_raster_setup_band_format(&r, fb, w, screen_h, rows, stride,
                                      format))
        fail("a valid layout was rejected");
    check_clip(&r);

    uint8_t *before = malloc(stride * (size_t) rows);
    if (!before)
        abort();
    for (int i = 0; i < MAX_OPS && fz_left(in) > 0; i++) {
        memcpy(before, fb, stride * (size_t) rows);
        int op = next_op(in);
        bool clear = op == 14;
        bool moves_only = op >= 11 && op <= 13; /* clip and band calls */
        int x0 = r.clip_min_x, y0 = r.clip_min_y, x1 = r.clip_max_x,
            y1 = r.clip_max_y;
        int band0 = r.band_y0, band1 = iui_raster_band_end(&r);
        raster_op(&r, in);
        check_clip(&r);

        /* A clip or band call draws nothing; after a band move the storage is
         * the same bytes, read as other rows
         */
        if (moves_only || band0 != r.band_y0)
            check_outside(&r, before, 0, 0, 0, 0);
        else if (clear)
            check_outside(&r, before, 0, band0, r.width, band1);
        else
            check_outside(&r, before, x0, y0, x1, y1);
    }
    free(before);
    free(fb);
}

static void run_surface(fz_in *in)
{
    uint8_t cfg = fz_u8(in);
    iui_pixel_format_t format = cfg & 1 ? IUI_PIXEL_RGB565 : IUI_PIXEL_ARGB8888;
    int w = 1 + fz_u8(in) % SCREEN_W;
    int h = 1 + fz_u8(in) % SCREEN_H;
    iui_sw_surface_t s;
    memset(&s, 0, sizeof(s));
    if (!iui_sw_surface_resize_format(&s, w, h, fz_float(in), format))
        fail("a valid surface was rejected");
    size_t bytes = iui_raster_buffer_bytes(h, s.raster.stride_bytes);
    uint8_t *before = malloc(bytes);
    if (!before)
        abort();

    for (int i = 0; i < MAX_OPS && fz_left(in) > 0; i++) {
        memcpy(before, s.pixels, bytes);
        int x0 = s.raster.clip_min_x, y0 = s.raster.clip_min_y,
            x1 = s.raster.clip_max_x, y1 = s.raster.clip_max_y;
        bool clips = false, begins = false;
        uint32_t color = fz_u32(in);
        switch (fz_u8(in) % 8) {
        case 0: {
            iui_rect_t rect = {fz_float(in), fz_float(in), fz_float(in),
                               fz_float(in)};
            iui_sw_draw_box(rect, fz_float(in), color, &s);
            break;
        }
        case 1: {
            float a = fz_float(in), b = fz_float(in), c = fz_float(in),
                  d = fz_float(in);
            iui_sw_draw_line(a, b, c, d, fz_float(in), color, &s);
            break;
        }
        case 2: {
            float a = fz_float(in), b = fz_float(in), c = fz_float(in);
            iui_sw_draw_circle(a, b, c, color, fz_u32(in), fz_float(in), &s);
            break;
        }
        case 3: {
            float a = fz_float(in), b = fz_float(in), c = fz_float(in),
                  d = fz_float(in), e = fz_float(in);
            iui_sw_draw_arc(a, b, c, d, e, fz_float(in), color, &s);
            break;
        }
        case 4: {
            uint16_t a = (uint16_t) (fz_u8(in) << 8 | fz_u8(in));
            uint16_t b = (uint16_t) (fz_u8(in) << 8 | fz_u8(in));
            uint16_t c = (uint16_t) (fz_u8(in) << 8 | fz_u8(in));
            uint16_t d = (uint16_t) (fz_u8(in) << 8 | fz_u8(in));
            iui_sw_set_clip_rect(a, b, c, d, &s);
            clips = true;
            break;
        }
        case 5: {
            int n = 2 + fz_u8(in) % 6;
            for (int k = 0; k < n; k++) {
                float a = fz_float(in), b = fz_float(in);
                switch (fz_u8(in) % 3) {
                case 0:
                    iui_sw_path_move(a, b, &s);
                    break;
                case 1:
                    iui_sw_path_line(a, b, &s);
                    break;
                default:
                    iui_sw_path_curve(a, b, fz_float(in), fz_float(in),
                                      fz_float(in), fz_float(in), &s);
                }
            }
            iui_sw_path_stroke(fz_float(in), color, &s);
            (void) iui_sw_path_overflowed(&s);
            break;
        }
        case 6:
            iui_sw_surface_begin(&s, color);
            begins = true;
            break;
        default:
            iui_sw_set_clip_rect(0, 0, UINT16_MAX, UINT16_MAX, &s);
            clips = true;
        }
        check_clip(&s.raster);
        if (begins) /* clears the band, padding stays */
            check_outside(&s.raster, before, 0, s.raster.band_y0,
                          s.raster.width, iui_raster_band_end(&s.raster));
        else if (clips) /* a clip call draws nothing */
            check_outside(&s.raster, before, 0, 0, 0, 0);
        else
            check_outside(&s.raster, before, x0, y0, x1, y1);
    }
    free(before);
    iui_sw_surface_free(&s);
}

/* Layouts: the setup functions accept exactly the valid ones */
static void run_layout(fz_in *in)
{
    static uint64_t storage[4]; /* aligned for any pixel; never dereferenced */
    uint8_t cfg = fz_u8(in);
    iui_pixel_format_t format = cfg & 1 ? IUI_PIXEL_RGB565 : IUI_PIXEL_ARGB8888;
    size_t px = iui_pixel_bytes(format);
    void *fb = cfg & 2 ? (void *) ((uint8_t *) storage + 1 + (cfg >> 2) % 3)
                       : (void *) storage;
    if (cfg & 0x80)
        fb = NULL;
    int w = fz_int(in), h = fz_int(in);
    size_t stride;
    switch (fz_u8(in) % 6) {
    case 0:
        stride = 0;
        break;
    case 1:
        stride = (size_t) fz_u8(in);
        break;
    case 2:
        stride = (size_t) w * px;
        break;
    case 3:
        stride = SIZE_MAX - fz_u8(in);
        break;
    case 4:
        stride = h > 0 ? SIZE_MAX / (size_t) h + fz_u8(in) % 3 - 1 : 0;
        break;
    default:
        stride = (size_t) fz_u64(in);
    }

    /* The model: what "valid" means, independent of the implementation */
    size_t eff = stride;
    if (w > 0 && stride == 0)
        eff = (size_t) w * px;
    bool valid = fb && (uintptr_t) fb % px == 0 && w > 0 && h > 0 &&
                 eff >= (size_t) w * px && eff % px == 0 &&
                 eff <= SIZE_MAX / (size_t) h;

    iui_raster_ctx_t r, saved;
    memset(&r, 0x5A, sizeof(r));
    saved = r;
    bool ok = iui_raster_setup_format(&r, fb, w, h, stride, format);
    if (ok != valid)
        fail("setup disagrees with the layout rules");
    if (!ok) {
        if (memcmp(&r, &saved, sizeof(r)) != 0)
            fail("a rejected layout changed the context");
    } else {
        if (r.width != w || r.height != h || r.stride_bytes != eff ||
            r.clip_max_x != w || r.clip_max_y != h)
            fail("an accepted layout was set up wrongly");
        check_clip(&r);
    }

    int screen_h = fz_int(in), rows = fz_int(in);
    memset(&r, 0x5A, sizeof(r));
    saved = r;
    bool band_ok =
        iui_raster_setup_band_format(&r, fb, w, screen_h, rows, stride, format);
    size_t beff = stride;
    if (w > 0 && stride == 0)
        beff = (size_t) w * px;
    bool band_valid = fb && (uintptr_t) fb % px == 0 && w > 0 && rows > 0 &&
                      screen_h > 0 && beff >= (size_t) w * px &&
                      beff % px == 0 && beff <= SIZE_MAX / (size_t) rows;
    if (band_ok != band_valid)
        fail("band setup disagrees with the layout rules");
    if (band_ok)
        check_clip(&r);
    else if (memcmp(&r, &saved, sizeof(r)) != 0)
        fail("a rejected band layout changed the context");
}

/* The entry point libFuzzer calls */
int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    fz_in in = {data, size};
    switch (fz_u8(&in) % 3) {
    case 0:
        run_geometry(&in);
        break;
    case 1:
        run_surface(&in);
        break;
    default:
        run_layout(&in);
    }
    return 0;
}
