/*
 * Test Infrastructure Implementation
 *
 * Shared test counters, mock renderers, and context factory.
 */

#include "common.h"

/* Test Counters */

int g_tests_run = 0, g_tests_passed = 0, g_tests_failed = 0;
int g_verbose = 0;

/* Renderer callback counters */
int g_draw_box_calls = 0, g_draw_text_calls = 0, g_set_clip_calls = 0;
int g_draw_line_calls = 0, g_draw_circle_calls = 0, g_draw_arc_calls = 0;

/* Last call parameters for verification */
float g_last_box_x, g_last_box_y, g_last_box_w, g_last_box_h;
uint32_t g_last_box_color;

/* Extended last call parameters for clip */
uint16_t g_last_clip_min_x, g_last_clip_min_y;
uint16_t g_last_clip_max_x, g_last_clip_max_y;

/* Last text origin and line color, for layout and color checks */
float g_last_text_x;
uint32_t g_last_line_color;

/* Section tracking */
int g_section_failed;
const char *g_section_name;

/* Mock Renderer Callbacks */

void mock_draw_box(iui_rect_t rect, float r, uint32_t color, void *user)
{
    (void) user;
    g_draw_box_calls++;
    g_last_box_x = rect.x;
    g_last_box_y = rect.y;
    g_last_box_w = rect.width;
    g_last_box_h = rect.height;
    g_last_box_color = color;
    if (g_verbose > 1) {
        printf("draw_box(%.1f, %.1f, %.1f, %.1f, %.1f, 0x%08X)\n", rect.x,
               rect.y, rect.width, rect.height, r, color);
    }
}

void mock_draw_text(float x,
                    float y,
                    const char *text,
                    uint32_t color,
                    void *user)
{
    (void) user;
    g_draw_text_calls++;
    g_last_text_x = x;
    if (g_verbose > 1) {
        printf("draw_text(%.1f, %.1f, \"%s\", 0x%08X)\n", x, y,
               text ? text : "(null)", color);
    }
}

void mock_set_clip(uint16_t min_x,
                   uint16_t min_y,
                   uint16_t max_x,
                   uint16_t max_y,
                   void *user)
{
    (void) user;
    g_set_clip_calls++;
    g_last_clip_min_x = min_x, g_last_clip_min_y = min_y;
    g_last_clip_max_x = max_x, g_last_clip_max_y = max_y;
    if (g_verbose > 1)
        printf("set_clip_rect(%u, %u, %u, %u)\n", min_x, min_y, max_x, max_y);
}

float mock_text_width(const char *text, void *user)
{
    (void) user;
    if (!text)
        return 0.0f;
    return 8.0f * (float) strlen(text);
}

int g_text_width_calls;

float counting_text_width(const char *text, void *user)
{
    g_text_width_calls++;
    return mock_text_width(text, user);
}

void mock_draw_line(float x0,
                    float y0,
                    float x1,
                    float y1,
                    float width,
                    uint32_t color,
                    void *user)
{
    (void) x0, (void) y0, (void) x1, (void) y1;
    (void) width, (void) user;
    g_draw_line_calls++;
    g_last_line_color = color;
}

void mock_draw_circle(float cx,
                      float cy,
                      float radius,
                      uint32_t fill,
                      uint32_t stroke,
                      float stroke_w,
                      void *user)
{
    (void) cx, (void) cy, (void) radius;
    (void) fill, (void) stroke, (void) stroke_w, (void) user;
    g_draw_circle_calls++;
}

void mock_draw_arc(float cx,
                   float cy,
                   float radius,
                   float start,
                   float end,
                   float width,
                   uint32_t color,
                   void *user)
{
    (void) cx, (void) cy, (void) radius, (void) start;
    (void) end, (void) width, (void) color, (void) user;
    g_draw_arc_calls++;
}

void reset_counters(void)
{
    g_draw_box_calls = 0;
    g_draw_text_calls = 0;
    g_set_clip_calls = 0;
    g_draw_line_calls = 0;
    g_draw_circle_calls = 0;
    g_draw_arc_calls = 0;
}

/* Text draw log */

test_text_entry g_text_log[TEST_TEXT_LOG_SIZE];
int g_text_log_count;

void test_log_draw_text(float x,
                        float y,
                        const char *text,
                        uint32_t color,
                        void *user)
{
    mock_draw_text(x, y, text, color, user);
    if (!text || g_text_log_count >= TEST_TEXT_LOG_SIZE)
        return;
    test_text_entry *e = &g_text_log[g_text_log_count++];
    e->x = x, e->y = y;
    snprintf(e->text, sizeof(e->text), "%s", text);
}

const test_text_entry *test_find_logged_text(const char *text)
{
    for (int i = g_text_log_count - 1; i >= 0; i--) {
        if (!strcmp(g_text_log[i].text, text))
            return &g_text_log[i];
    }
    return NULL;
}

test_box_entry g_box_log[TEST_BOX_LOG_SIZE];
int g_box_log_count;

void test_log_draw_box(iui_rect_t rect, float r, uint32_t color, void *user)
{
    (void) r, (void) user;
    if (g_box_log_count < TEST_BOX_LOG_SIZE)
        g_box_log[g_box_log_count++] = (test_box_entry) {rect, color};
}

iui_rect_t test_last_box_of(uint32_t color)
{
    for (int i = g_box_log_count - 1; i >= 0; i--) {
        if (g_box_log[i].color == color)
            return g_box_log[i].rect;
    }
    return (iui_rect_t) {0};
}

int test_count_boxes_of(uint32_t color)
{
    int n = 0;
    for (int i = 0; i < g_box_log_count; i++)
        n += g_box_log[i].color == color;
    return n;
}

char g_text_clip_first;
uint16_t g_text_clip[4];

void test_capture_text_clip(float x,
                            float y,
                            const char *text,
                            uint32_t color,
                            void *user)
{
    (void) x, (void) y, (void) color, (void) user;
    if (text[0] == g_text_clip_first) {
        g_text_clip[0] = g_last_clip_min_x, g_text_clip[1] = g_last_clip_min_y;
        g_text_clip[2] = g_last_clip_max_x, g_text_clip[3] = g_last_clip_max_y;
    }
}

/* Test Context Factory */

iui_context *create_test_context(void *buffer, bool with_vector_prims)
{
    iui_config_t config = {
        .buffer = buffer,
        .buffer_size = iui_min_memory_size(),
        .font_height = 16.0f,
        .renderer =
            {
                .draw_box = mock_draw_box,
                .draw_text = mock_draw_text,
                .set_clip_rect = mock_set_clip,
                .text_width = mock_text_width,
                .draw_line = with_vector_prims ? mock_draw_line : NULL,
                .draw_circle = with_vector_prims ? mock_draw_circle : NULL,
                .draw_arc = with_vector_prims ? mock_draw_arc : NULL,
                .user = NULL,
            },
        .vector = NULL,
    };
    return iui_init(&config);
}

iui_context *test_make_ctx(void **buffer, const iui_config_t *base)
{
    *buffer = malloc(iui_min_memory_size());
    if (!*buffer)
        return NULL;
    iui_config_t cfg = *base;
    cfg.buffer = *buffer;
    cfg.buffer_size = iui_min_memory_size();
    cfg.font_height = 16.f;
    iui_context *ui = iui_init(&cfg);
    if (!ui) {
        free(*buffer);
        *buffer = NULL;
    }
    return ui;
}

/* Deliver a full left click (press and release) at (x, y) for the next frame */
void test_simulate_click(iui_context *ctx, float x, float y)
{
    test_mouse_pos(ctx, x, y);
    test_mouse_buttons(ctx, IUI_MOUSE_LEFT, 0);
    test_mouse_buttons(ctx, 0, IUI_MOUSE_LEFT);
}

bool test_frame_status_ok(const iui_context *ctx, const char *what)
{
    if (iui_get_status(ctx) != IUI_ERR_MISUSE)
        return true;
    printf("  [FAIL] %s: IUI_ERR_MISUSE (detail %d)\n", what,
           (int) iui_get_status_detail(ctx));
    g_tests_failed++;
    return false;
}

bool test_scrim_logged(float w, float h)
{
    for (int i = 0; i < g_box_log_count; i++) {
        iui_rect_t r = g_box_log[i].rect;
        uint32_t a = g_box_log[i].color >> 24;
        if (r.x == 0.f && r.y == 0.f && r.width >= w && r.height >= h &&
            a > 0 && a < 0xFF && (g_box_log[i].color & 0x00FFFFFFu) == 0)
            return true;
    }
    return false;
}
