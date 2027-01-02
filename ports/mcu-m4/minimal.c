/*
 * Framebuffer-free image of the Cortex-M4 reference port
 *
 * The core and the settings fixture with a renderer that draws nothing: what a
 * part pays for the library alone, without a rasterizer, a band buffer, a
 * command buffer or a font. It runs one frame and exits. `make size` reports
 * it next to the full image.
 */

#include "fixture-settings.h"
#include "frame.h"
#include "semihost.h"

static uint64_t context_memory[MCU_BUDGET_CONTEXT / sizeof(uint64_t)];

static void no_box(iui_rect_t rect, float radius, uint32_t color, void *user)
{
    (void) rect, (void) radius, (void) color, (void) user;
}

static void no_clip(uint16_t x0,
                    uint16_t y0,
                    uint16_t x1,
                    uint16_t y1,
                    void *user)
{
    (void) x0, (void) y0, (void) x1, (void) y1, (void) user;
}

static void no_text(float x,
                    float y,
                    const char *text,
                    uint32_t color,
                    void *user)
{
    (void) x, (void) y, (void) text, (void) color, (void) user;
}

int main(void)
{
    if (iui_min_memory_size() > sizeof(context_memory))
        return 1;
    iui_context *ctx = iui_init(&(iui_config_t) {
        .buffer = context_memory,
        .buffer_size = sizeof(context_memory),
        .renderer = {.draw_box = no_box,
                     .draw_text = no_text,
                     .set_clip_rect = no_clip,
                     .text_width = iui_font5x7_text_width},
        .font_height = MCU_FONT_HEIGHT,
    });
    if (!ctx)
        return 1;
    fixture_settings_frame(ctx, MCU_SCREEN_W, MCU_SCREEN_H);
    bool ok = iui_get_status(ctx) == IUI_OK;
    semihost_puts(ok ? "result=ok\n" : "result=fail\n");
    return !ok;
}
