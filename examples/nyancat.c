/*
 * examples/nyancat.c - frame-based sprite animation from RLE data
 */

#include "demo.h"
#include "nyancat-data.h"

/* Nyancat animation state */
#define NYANCAT_PALETTE_SIZE 14
#define NYANCAT_FRAME_WIDTH 64
#define NYANCAT_FRAME_HEIGHT 64
#define NYANCAT_TOTAL_FRAMES 12
#define NYANCAT_PIXEL_COUNT (NYANCAT_FRAME_WIDTH * NYANCAT_FRAME_HEIGHT)

static const uint32_t nyancat_palette_colors[14] = {
    0xFF010157, 0xFFFFFFFF, 0xFF000000, 0xFFE0B482, 0xFFFF69B4,
    0xFFFC0FC0, 0xFFFF0000, 0xFFFFA500, 0xFFFFFF00, 0xFF00C800,
    0xFF0B86F3, 0xFF9370DB, 0xFFAAAAAA, 0xFFFFDEAD,
};

static int nyancat_current_frame = 0;
static float nyancat_frame_time = 0.0f;
static const float NYANCAT_FRAME_INTERVAL = 0.08f;
static uint8_t nyancat_all_frames[NYANCAT_TOTAL_FRAMES][4096];
static bool nyancat_frames_initialized = false;

static void decompress_baseline_frame(const uint8_t *opcodes,
                                      const uint8_t *data_end,
                                      uint8_t *output)
{
    int output_pos = 0, current_color = 0;
    const uint8_t *p = opcodes;

    for (int j = 0; j < NYANCAT_PIXEL_COUNT; j++)
        output[j] = 0;

    while (output_pos < NYANCAT_PIXEL_COUNT && p < data_end) {
        uint8_t opcode = *p++;
        if (opcode == 0xFF) {
            break;
        } else if ((opcode & 0xF0) == 0x00) {
            current_color = opcode & 0x0F;
        } else if ((opcode & 0xF0) == 0x20) {
            int count = (opcode & 0x0F) + 1;
            for (int j = 0; j < count && output_pos < NYANCAT_PIXEL_COUNT; j++)
                output[output_pos++] = current_color;
        } else if ((opcode & 0xF0) == 0x30) {
            int count = ((opcode & 0x0F) + 1) * 16;
            for (int j = 0; j < count && output_pos < NYANCAT_PIXEL_COUNT; j++)
                output[output_pos++] = current_color;
        } else {
            break;
        }
    }
}

static void decompress_delta_frame(const uint8_t *prev_frame,
                                   const uint8_t *opcodes,
                                   const uint8_t *data_end,
                                   uint8_t *output)
{
    for (int i = 0; i < NYANCAT_PIXEL_COUNT; i++)
        output[i] = prev_frame[i];

    int pos = 0, current_color = 0;
    const uint8_t *p = opcodes;

    while (pos < NYANCAT_PIXEL_COUNT && p < data_end) {
        uint8_t opcode = *p++;
        if (opcode == 0xFF) {
            break;
        } else if ((opcode & 0xF0) == 0x00) {
            current_color = opcode & 0x0F;
        } else if ((opcode & 0xF0) == 0x10) {
            pos += (opcode & 0x0F) + 1;
        } else if ((opcode & 0xF0) == 0x20) {
            int count = (opcode & 0x0F) + 1;
            for (int j = 0; j < count && pos < NYANCAT_PIXEL_COUNT; j++)
                output[pos++] = current_color;
        } else if ((opcode & 0xF0) == 0x30) {
            pos += ((opcode & 0x0F) + 1) * 16;
        } else if ((opcode & 0xF0) == 0x40) {
            int count = ((opcode & 0x0F) + 1) * 16;
            for (int j = 0; j < count && pos < NYANCAT_PIXEL_COUNT; j++)
                output[pos++] = current_color;
        } else if ((opcode & 0xF0) == 0x50) {
            pos += ((opcode & 0x0F) + 1) * 64;
        } else {
            break;
        }
    }
}

static void nyancat_init_frames(void)
{
    if (nyancat_frames_initialized)
        return;

    /* Frame 0: baseline decompression */
    uint16_t offset = nyancat_frame_offsets[0];
    uint16_t next_offset = nyancat_frame_offsets[1];
    const uint8_t *frame_data = &nyancat_compressed_data[offset];
    const uint8_t *data_end = &nyancat_compressed_data[next_offset];
    decompress_baseline_frame(frame_data, data_end, nyancat_all_frames[0]);

    /* Frames 1-11: delta decompression */
    for (int i = 1; i < NYANCAT_TOTAL_FRAMES; i++) {
        offset = nyancat_frame_offsets[i];
        next_offset = (i < NYANCAT_TOTAL_FRAMES - 1)
                          ? nyancat_frame_offsets[i + 1]
                          : sizeof(nyancat_compressed_data);
        frame_data = &nyancat_compressed_data[offset];
        data_end = &nyancat_compressed_data[next_offset];
        decompress_delta_frame(nyancat_all_frames[i - 1], frame_data, data_end,
                               nyancat_all_frames[i]);
    }

    nyancat_frames_initialized = true;
}

static void update_nyancat_animation(float delta_time)
{
    nyancat_frame_time += delta_time;
    if (nyancat_frame_time >= NYANCAT_FRAME_INTERVAL) {
        nyancat_current_frame =
            (nyancat_current_frame + 1) % NYANCAT_TOTAL_FRAMES;
        nyancat_frame_time = 0.0f;
    }
}

static void nyancat_draw(const demo_env_t *env)
{
    iui_context *ui = env->ui;
    iui_port_ctx *port = env->port;
    demo_window_begin(env, &demo_nyancat);
    if (iui_layout_begin(
            ui, &(iui_layout_opts_t) {.child_count = 1, .cross = 280.f})) {
        iui_rect_t area = iui_layout_next(ui, NULL);

        float pixel_width = area.width / NYANCAT_FRAME_WIDTH;
        float pixel_height = area.height / NYANCAT_FRAME_HEIGHT;
        float pixel_size =
            (pixel_width < pixel_height) ? pixel_width : pixel_height;

        float total_width = pixel_size * NYANCAT_FRAME_WIDTH;
        float total_height = pixel_size * NYANCAT_FRAME_HEIGHT;
        float start_x = area.x + (area.width - total_width) * 0.5f;
        float start_y = area.y + (area.height - total_height) * 0.5f;

        const uint8_t *frame_pixels = nyancat_all_frames[nyancat_current_frame];

        /* Get renderer callbacks for portable rendering */
        iui_renderer_t callbacks = g_iui_port.get_renderer_callbacks(port);

        /* Fill background using draw_box callback */
        uint32_t bg_color = nyancat_palette_colors[0];
        iui_rect_t bg_rect = {start_x, start_y, total_width, total_height};
        callbacks.draw_box(bg_rect, 0, bg_color, callbacks.user);

        /* Draw pixels using draw_box callback (portable across all backends) */
        for (int row = 0; row < NYANCAT_FRAME_HEIGHT; row++) {
            for (int col = 0; col < NYANCAT_FRAME_WIDTH; col++) {
                uint8_t palette_idx =
                    frame_pixels[row * NYANCAT_FRAME_WIDTH + col];
                if (palette_idx >= NYANCAT_PALETTE_SIZE)
                    palette_idx = 0;
                if (palette_idx == 0)
                    continue;

                uint32_t color = nyancat_palette_colors[palette_idx];
                float px = start_x + col * pixel_size;
                float py = start_y + row * pixel_size;

                iui_rect_t pixel_rect = {px, py, pixel_size, pixel_size};
                callbacks.draw_box(pixel_rect, 0, color, callbacks.user);
            }
        }

        iui_layout_end(ui);
    }
    (void) port; /* Suppress unused parameter warning */
    demo_window_end(env);
}

const demo_t demo_nyancat = {
    .id = "nyancat",
    .title = "Nyan Cat",
    .width = 390,
    .window_flags = IUI_WINDOW_RESIZABLE,
    .init = nyancat_init_frames,
    .update = update_nyancat_animation,
    .draw = nyancat_draw,
};
