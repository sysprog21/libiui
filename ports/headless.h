/*
 * ports/headless.h - Headless Backend Test Harness API
 *
 * This header exposes testing utilities for automated UI testing. NOT part of
 * the core libiui API - only for test infrastructure.
 *
 * C Usage:
 *   #include "ports/port.h"
 *   #include "ports/headless.h"
 *
 *   iui_port_ctx *ctx = g_iui_port.init(800, 600, "Test");
 *   iui_headless_set_max_frames(ctx, 10);
 *
 *   // Input injection for interaction testing
 *   iui_headless_inject_click(ctx, 100.0f, 50.0f);
 *   iui_headless_inject_key(ctx, IUI_KEY_TAB);
 *   iui_headless_inject_text(ctx, 'A');
 *
 *   // ... run test frames ...
 *   iui_headless_save_screenshot(ctx, "output.png");
 *
 *   iui_headless_stats_t stats;
 *   iui_headless_get_stats(ctx, &stats);
 *   printf("Draw calls: %u\n", stats.draw_box_calls);
 *
 * Python Integration (three test categories):
 *   python3 scripts/headless-test.py              # Run all tests
 *   python3 scripts/headless-test.py --list       # List available tests
 *   python3 scripts/headless-test.py -t button    # Specific widget test
 *   python3 scripts/headless-test.py -t click_button  # Interaction test
 *   python3 scripts/headless-test.py --interact   # Interaction tests only
 *   python3 scripts/headless-test.py --md3        # MD3 spec validation only
 *   python3 scripts/headless-test.py -s           # Save screenshots
 *   python3 scripts/headless-test.py -v           # Verbose output
 *
 * Test Categories:
 *   - Widget tests: Basic rendering validation
 *   - Interaction tests: Input injection + state validation
 *   - MD3 tests: Material Design 3 compliance from md3-spec.dsl
 *
 * See IMPROVE.md "CI/CD Integration" for GitHub Actions examples.
 */

#ifndef IUI_HEADLESS_H
#define IUI_HEADLESS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "port.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Frame Control API */

/* Set maximum frames before auto-exit (0 = unlimited) */
void iui_headless_set_max_frames(iui_port_ctx *ctx, unsigned long max_frames);

/* Get current frame count */
unsigned long iui_headless_get_frame_count(iui_port_ctx *ctx);

/* Input Injection API */

/* Inject full input state for the next frame */
void iui_headless_inject_input(iui_port_ctx *ctx, const iui_port_input *input);

/* Inject a mouse click at (x, y) */
void iui_headless_inject_click(iui_port_ctx *ctx, float x, float y);

/* Inject a key press */
void iui_headless_inject_key(iui_port_ctx *ctx, int key);

/* Inject text input (Unicode codepoint) */
void iui_headless_inject_text(iui_port_ctx *ctx, uint32_t codepoint);

/* Framebuffer Access API */

/* Create a port like g_iui_port.init() whose framebuffer rows are @a
 * stride_bytes apart, 0 for packed rows. A stride must be a multiple of 4 and
 * at least width * 4, and the buffer it implies must fit in size_t. Bytes past
 * the width * 4 of a row are never written, and screenshots and shared memory
 * carry packed rows.
 *
 * Returns NULL when the layout is not valid or memory runs out.
 */
iui_port_ctx *iui_headless_init_stride(int width,
                                       int height,
                                       size_t stride_bytes);

/* Like iui_headless_init_stride() for pixels of @a format. An RGB565
 * framebuffer is opaque uint16_t in host byte order; its stride must be a
 * multiple of 2 and at least width * 2. Screenshots, shared memory and
 * iui_headless_get_pixel() carry ARGB32, decoded from RGB565 with alpha 255.
 * g_iui_port.init() makes ARGB32, unless the build sets PORT_SW_RGB565.
 *
 * Returns NULL when the format or layout is not valid or memory runs out.
 */
iui_port_ctx *iui_headless_init_format(int width,
                                       int height,
                                       size_t stride_bytes,
                                       iui_pixel_format_t format);

/* Pixel format of the framebuffer; ARGB8888 without one */
iui_pixel_format_t iui_headless_get_pixel_format(const iui_port_ctx *ctx);

/* Bytes between the starts of two framebuffer rows of the raw pointer below, or
 * 0 if framebuffer not enabled.
 */
size_t iui_headless_get_framebuffer_stride(const iui_port_ctx *ctx);

/* Get raw framebuffer pointer. Pixels are uint32_t ARGB32 or uint16_t RGB565,
 * see iui_headless_get_pixel_format(); cast to that type. Rows are
 * iui_headless_get_framebuffer_stride() bytes apart.
 *
 * Returns NULL if framebuffer not enabled.
 */
const void *iui_headless_get_framebuffer(iui_port_ctx *ctx);

/* Get framebuffer dimensions */
void iui_headless_get_framebuffer_size(const iui_port_ctx *ctx,
                                       int *width,
                                       int *height);

/* Get pixel color at (x, y)
 *
 * Returns 0 if out of bounds.
 */
uint32_t iui_headless_get_pixel(iui_port_ctx *ctx, int x, int y);

/* Screenshot Export API */

/* Save framebuffer as PNG file
 *
 * Returns true on success.
 */
bool iui_headless_save_screenshot(iui_port_ctx *ctx, const char *path);

/* Statistics API */

typedef struct {
    uint32_t draw_box_calls;
    uint32_t draw_line_calls;
    uint32_t draw_circle_calls;
    uint32_t draw_arc_calls;
    uint32_t set_clip_calls;
    uint32_t path_stroke_calls;
    uint64_t total_pixels_drawn;
    unsigned long frame_count;
} iui_headless_stats_t;

/* Get rendering statistics */
void iui_headless_get_stats(iui_port_ctx *ctx, iui_headless_stats_t *stats);

/* Reset statistics counters */
void iui_headless_reset_stats(iui_port_ctx *ctx);

#ifdef __cplusplus
}
#endif

#endif /* IUI_HEADLESS_H */
