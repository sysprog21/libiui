/*
 * What the firmware and the host reference both draw: the settings fixture on a
 * 320x240 RGB565 panel with the 5x7 bitmap font. Both render the same number of
 * frames in a fresh context, so the frame they end with is the same.
 */

#ifndef MCU_FRAME_H
#define MCU_FRAME_H

#include "iui_config.h"

#include "iui.h"
#include "port-font.h"
#include "port-sw.h"

#define MCU_SCREEN_W 320
#define MCU_SCREEN_H 240
#define MCU_BG_COLOR 0xFF000000u

/* Frames per run: the first is the cold one (empty text cache), the last is
 * captured. The timing percentiles are taken over all of them.
 */
#define MCU_FRAMES 16
#define MCU_CAPTURE_PATH "mcu-frame.rgb565"

/* The fixed budgets of the gate (bytes), as the TODO and docs state them */
#define MCU_BUDGET_CONTEXT 8192u
#define MCU_BUDGET_COMMANDS 12288u
#define MCU_BUDGET_MEMORY 61440u /* static data and peak stack */

/* Fill @a render_ops and @a ops with what draws on @a surface: the rasterizer
 * for shapes, the bitmap font for text. Text is not vector text, so a frame
 * records one command per string instead of one per glyph stroke.
 */
static inline void mcu_bind(iui_sw_surface_t *surface,
                            iui_renderer_t *render_ops)
{
    iui_vector_t unused;
    iui_sw_surface_bind(surface, render_ops, &unused);
    iui_sw_bind_font5x7(render_ops);
}

/* iui_config_t.font_height of the bitmap font: the glyph height */
#define MCU_FONT_HEIGHT ((float) (7 * IUI_FONT5X7_DOT))

#endif /* MCU_FRAME_H */
