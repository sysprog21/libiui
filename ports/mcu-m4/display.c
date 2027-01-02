#include <string.h>

#include "display.h"
#include "semihost.h"

void display_init(display_t *d, int width, int height)
{
    memset(d, 0, sizeof(*d));
    d->width = width;
    d->height = height;
    d->capture = -1;
}

void display_begin_frame(display_t *d, const char *capture_path)
{
    d->next_row = 0;
    d->frame_ok = true;
    if (capture_path) {
        d->capture = semihost_open_write(capture_path, strlen(capture_path));
        if (d->capture < 0) {
            d->capture = -1;
            d->bad++;
            d->frame_ok = false;
        }
    }
}

void display_write_band(display_t *d,
                        int y0,
                        int rows,
                        const void *pixels,
                        size_t pitch)
{
    size_t row_bytes = (size_t) d->width * sizeof(uint16_t);
    if (y0 != d->next_row || rows <= 0 || rows > d->height - y0 ||
        pitch < row_bytes) {
        d->bad++;
        d->frame_ok = false;
        return;
    }
    const uint8_t *src = (const uint8_t *) pixels;
    for (int r = 0; r < rows; r++, src += pitch) {
        if (d->capture >= 0 && semihost_write(d->capture, src, row_bytes)) {
            d->bad++;
            d->frame_ok = false;
        }
        d->bytes += (uint32_t) row_bytes;
    }
    d->next_row = y0 + rows;
    d->bands++;
}

void display_end_frame(display_t *d)
{
    if (d->capture >= 0) {
        if (semihost_close(d->capture)) {
            d->bad++;
            d->frame_ok = false;
        }
        d->capture = -1;
    }
    if (d->next_row != d->height)
        d->frame_ok = false;
    if (d->frame_ok)
        d->frames++;
}
