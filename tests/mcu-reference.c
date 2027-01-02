/*
 * Headless reference for the Cortex-M4 port (ports/mcu-m4/)
 *
 * Draws the same frames as the firmware, with the same configuration, bitmap
 * font and RGB565 rasterizer, but directly into one full-size framebuffer on
 * the host: no command buffer and no bands. scripts/check-mcu.py compares the
 * frame it writes with the one the firmware sends to its fake display.
 *
 * Usage: mcu-reference <output.rgb565>
 */

#include <stdio.h>
#include <stdlib.h>

#include "fixture-settings.h"
#include "mcu-m4/frame.h"

int main(int argc, char **argv)
{
    if (argc != 2) {
        fprintf(stderr, "usage: %s <output.rgb565>\n", argv[0]);
        return 2;
    }
    iui_sw_surface_t surface = {0};
    if (!iui_sw_surface_resize_format(&surface, MCU_SCREEN_W, MCU_SCREEN_H, 1.f,
                                      IUI_PIXEL_RGB565))
        return 1;
    iui_renderer_t render;
    mcu_bind(&surface, &render);

    void *memory = calloc(1, iui_min_memory_size());
    iui_context *ctx = iui_init(&(iui_config_t) {
        .buffer = memory,
        .buffer_size = iui_min_memory_size(),
        .renderer = render,
        .font_height = MCU_FONT_HEIGHT,
    });
    if (!ctx)
        return 1;

    for (int f = 0; f < MCU_FRAMES; f++) {
        iui_sw_surface_begin(&surface, MCU_BG_COLOR);
        fixture_settings_frame(ctx, MCU_SCREEN_W, MCU_SCREEN_H);
    }

    FILE *out = fopen(argv[1], "wb");
    if (!out)
        return 1;
    size_t row_bytes = MCU_SCREEN_W * sizeof(uint16_t);
    int status = 0;
    for (int y = 0; y < MCU_SCREEN_H; y++)
        if (fwrite((uint8_t *) surface.pixels +
                       (size_t) y * iui_sw_surface_pitch(&surface),
                   1, row_bytes, out) != row_bytes)
            status = 1;
    if (fclose(out))
        status = 1;
    iui_sw_surface_free(&surface);
    free(memory);
    return status;
}
