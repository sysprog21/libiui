/*
 * Fake display of the reference port
 *
 * A panel driver takes bands of RGB565 rows, in order, top to bottom. This one
 * keeps nothing: it counts what it is sent and, for the frame it is told to
 * capture, writes the bytes to a host file through semihosting, so that the
 * test can assemble the frame and compare it with the headless render. The
 * time spent inside it is the transfer cost the frame timing leaves out.
 */

#ifndef MCU_DISPLAY_H
#define MCU_DISPLAY_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct {
    int width, height;
    int next_row;     /* first row the next band must start at */
    int capture;      /* semihosting handle of the capture file, or -1 */
    bool frame_ok;    /* every band of the frame so far arrived in order */
    uint32_t bands;   /* bands received since display_init() */
    uint32_t frames;  /* complete frames received */
    uint32_t bad;     /* bands out of order, out of range or not written */
    uint32_t bytes;   /* pixel bytes received */
} display_t;

void display_init(display_t *d, int width, int height);

/* Start a frame; with @a capture_path the frame is written to that host file
 * (NUL-terminated, at most 255 bytes), else only counted
 */
void display_begin_frame(display_t *d, const char *capture_path);

/* Receive @a rows rows of RGB565 pixels starting at screen row @a y0, each row
 * @a pitch bytes after the previous one. A band that does not continue where
 * the last one ended is counted in bad and dropped.
 */
void display_write_band(display_t *d,
                        int y0,
                        int rows,
                        const void *pixels,
                        size_t pitch);

void display_end_frame(display_t *d);

#endif /* MCU_DISPLAY_H */
