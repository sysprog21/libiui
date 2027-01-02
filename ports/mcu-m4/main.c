/*
 * Cortex-M4 reference port: the settings fixture in RGB565 bands
 *
 * Each frame is recorded once into a fixed command buffer and replayed once per
 * band of BAND_ROWS rows into a band-sized RGB565 buffer, which goes to a fake
 * display (display.h). The full frame never exists in RAM. The last frame is
 * also written to a host file through semihosting, for the comparison with the
 * headless render. The run prints "key=value" lines for scripts/check-mcu.py.
 */

#include "display.h"
#include "fixture-settings.h"
#include "frame.h"
#include "port-cmd.h"
#include "semihost.h"
#include "startup.h"
#include "systick.h"

#define BAND_ROWS 20
#define CMD_CAPACITY 256
#define CLIP_CAPACITY 16
#define TEXT_CAPACITY 1024

static uint16_t band_pixels[MCU_SCREEN_W * BAND_ROWS];
static uint64_t context_memory[MCU_BUDGET_CONTEXT / sizeof(uint64_t)];
static iui_cmd_t cmds[CMD_CAPACITY];
static iui_cmd_clip_t clips[CLIP_CAPACITY];
static char text[TEXT_CAPACITY];

static iui_sw_surface_t surface;
static display_t display;

typedef struct {
    uint32_t display_ticks; /* time spent handing bands to the display */
} run_t;

static void put_number(const char *key, uint32_t value)
{
    char line[48];
    char digits[11];
    size_t n = 0, len = 0;
    do {
        digits[n++] = (char) ('0' + value % 10);
        value /= 10;
    } while (value);
    while (key[len] && len < 30)
        line[len] = key[len], len++;
    line[len++] = '=';
    while (n)
        line[len++] = digits[--n];
    line[len++] = '\n';
    line[len] = '\0';
    semihost_puts(line);
}

static bool band_begin(int y0, int rows, void *user)
{
    (void) user;
    if (!iui_sw_surface_set_band(&surface, y0, rows))
        return false;
    iui_sw_surface_begin(&surface, MCU_BG_COLOR);
    return true;
}

static bool band_done(int y0, int rows, void *user)
{
    run_t *run = (run_t *) user;
    uint32_t t0 = systick_now();
    display_write_band(&display, y0, rows, band_pixels,
                       (size_t) iui_sw_surface_pitch(&surface));
    run->display_ticks += systick_elapsed(t0, systick_now());
    return display.frame_ok;
}

static void sort_ticks(uint32_t *v, int n)
{
    for (int i = 1; i < n; i++) {
        uint32_t x = v[i];
        int j = i - 1;
        for (; j >= 0 && v[j] > x; j--)
            v[j + 1] = v[j];
        v[j + 1] = x;
    }
}

int main(void)
{
    uint32_t render_ticks[MCU_FRAMES], display_ticks[MCU_FRAMES];
    int failed = 0;

    put_number("screen_w", MCU_SCREEN_W);
    put_number("screen_h", MCU_SCREEN_H);
    put_number("band_rows", BAND_ROWS);
    put_number("band_bytes", sizeof(band_pixels));
    put_number("frames", MCU_FRAMES);

    /* The surface draws into the band buffer; its rows are the panel's */
    surface = (iui_sw_surface_t) {.pixels = band_pixels,
                                  .width = MCU_SCREEN_W,
                                  .height = MCU_SCREEN_H,
                                  .scale = 1.f,
                                  .format = IUI_PIXEL_RGB565};
    if (!iui_raster_setup_band_format(&surface.raster, band_pixels,
                                      MCU_SCREEN_W, MCU_SCREEN_H, BAND_ROWS,
                                      MCU_SCREEN_W * sizeof(uint16_t),
                                      IUI_PIXEL_RGB565)) {
        semihost_puts("error: band setup\n");
        return 1;
    }
    iui_renderer_t real;
    mcu_bind(&surface, &real);

    size_t context_bytes = iui_min_memory_size();
    put_number("context_bytes", (uint32_t) context_bytes);
    put_number("context_budget", MCU_BUDGET_CONTEXT);
    if (context_bytes > sizeof(context_memory)) {
        semihost_puts("error: context does not fit its budget\n");
        return 1;
    }

    iui_cmdbuf_t buf;
    iui_cmdbuf_init(&buf, cmds, CMD_CAPACITY, clips, CLIP_CAPACITY, text,
                    TEXT_CAPACITY);
    iui_cmdbuf_wrap(&buf, &real, NULL);
    iui_context *ctx = iui_init(&(iui_config_t) {
        .buffer = context_memory,
        .buffer_size = sizeof(context_memory),
        .renderer = buf.renderer,
        .font_height = MCU_FONT_HEIGHT,
    });
    if (!ctx) {
        semihost_puts("error: iui_init\n");
        return 1;
    }
    iui_renderer_ext_t ext = iui_cmdbuf_renderer_ext();
    iui_set_renderer_ext(ctx, &ext);

    display_init(&display, MCU_SCREEN_W, MCU_SCREEN_H);
    systick_start();

    for (int f = 0; f < MCU_FRAMES; f++) {
        run_t run = {0};
        uint32_t t0 = systick_now();

        iui_cmdbuf_reset(&buf);
        fixture_settings_frame(ctx, MCU_SCREEN_W, MCU_SCREEN_H);
        if (iui_get_status(ctx) != IUI_OK) {
            put_number("status", (uint32_t) iui_get_status(ctx));
            put_number("status_detail", (uint32_t) iui_get_status_detail(ctx));
            failed = 1;
        }

        display_begin_frame(&display,
                            f == MCU_FRAMES - 1 ? MCU_CAPTURE_PATH : NULL);
        if (!iui_cmdbuf_replay_bands(&buf, &real, NULL, MCU_SCREEN_H, BAND_ROWS,
                                     band_begin, band_done, &run))
            failed = 1;
        display_end_frame(&display);

        uint32_t total = systick_elapsed(t0, systick_now());
        display_ticks[f] = run.display_ticks;
        render_ticks[f] = total - run.display_ticks;
    }

    sort_ticks(render_ticks, MCU_FRAMES);
    sort_ticks(display_ticks, MCU_FRAMES);
    int p95 = (MCU_FRAMES * 95 + 99) / 100 - 1;

    put_number("cmd_capacity", CMD_CAPACITY);
    put_number("cmd_peak", buf.cmd_peak);
    put_number("clip_capacity", CLIP_CAPACITY);
    put_number("clip_peak", buf.clip_peak);
    put_number("text_capacity", TEXT_CAPACITY);
    put_number("text_peak", buf.text_peak);
    put_number("dropped", buf.dropped_total);
    put_number("command_bytes",
               (uint32_t) iui_cmdbuf_bytes(CMD_CAPACITY, CLIP_CAPACITY,
                                           TEXT_CAPACITY));
    put_number("command_budget", MCU_BUDGET_COMMANDS);
    put_number("display_frames", display.frames);
    put_number("display_bands", display.bands);
    put_number("display_bad", display.bad);
    put_number("display_bytes_per_frame",
               display.frames ? display.bytes / display.frames : 0);
    put_number("render_ticks_median", render_ticks[MCU_FRAMES / 2]);
    put_number("render_ticks_p95", render_ticks[p95]);
    put_number("render_ticks_max", render_ticks[MCU_FRAMES - 1]);
    put_number("display_ticks_median", display_ticks[MCU_FRAMES / 2]);
    put_number("stack_peak", (uint32_t) startup_stack_peak_bytes());
    put_number("stack_free", (uint32_t) startup_stack_free_bytes());
    put_number("irq_stack", 0); /* no interrupt is enabled: SysTick is polled */
    semihost_puts(failed ? "result=fail\n" : "result=ok\n");
    return failed;
}
