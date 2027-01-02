/*
 * Test Infrastructure
 *
 * Shared test macros, mock renderers, and utilities. Include this header in all
 * test-*.c files.
 */

#ifndef TEST_COMMON_H
#define TEST_COMMON_H

#include <assert.h>
#include <float.h>
#include <math.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <iui_config.h>
#include "../src/internal.h"
#include "iui.h"

/* Test Counters (extern declarations) */
extern int g_tests_run;
extern int g_tests_passed;
extern int g_tests_failed;
extern int g_verbose;

/* Renderer callback counters */
extern int g_draw_box_calls;
extern int g_draw_text_calls;
extern int g_set_clip_calls;
extern int g_draw_line_calls;
extern int g_draw_circle_calls;
extern int g_draw_arc_calls;

/* Last call parameters for verification */
extern float g_last_box_x, g_last_box_y, g_last_box_w, g_last_box_h;
extern uint32_t g_last_box_color;

/* Extended last call parameters for clip */
extern uint16_t g_last_clip_min_x, g_last_clip_min_y;
extern uint16_t g_last_clip_max_x, g_last_clip_max_y;

/* Last text origin and line color */
extern float g_last_text_x;
extern uint32_t g_last_line_color;

/* One-event shorthands over iui_input() */
static inline void test_mouse_pos(iui_context *ctx, float x, float y)
{
    iui_input(ctx,
              &(iui_input_t) {.type = IUI_INPUT_MOUSE_POS, .x = x, .y = y});
}

static inline void test_mouse_buttons(iui_context *ctx,
                                      uint8_t pressed,
                                      uint8_t released)
{
    iui_input(ctx, &(iui_input_t) {.type = IUI_INPUT_MOUSE_BUTTONS,
                                   .pressed = pressed,
                                   .released = released});
}

static inline void test_key(iui_context *ctx, int key)
{
    iui_input(ctx, &(iui_input_t) {.type = IUI_INPUT_KEY, .key = key});
}

static inline void test_char(iui_context *ctx, int codepoint)
{
    iui_input(ctx,
              &(iui_input_t) {.type = IUI_INPUT_CHAR, .codepoint = codepoint});
}

static inline void test_modifiers(iui_context *ctx, uint8_t modifiers)
{
    iui_input(ctx, &(iui_input_t) {.type = IUI_INPUT_MODIFIERS,
                                   .modifiers = modifiers});
}

static inline void test_scroll(iui_context *ctx, float dx, float dy)
{
    iui_input(ctx, &(iui_input_t) {.type = IUI_INPUT_SCROLL, .x = dx, .y = dy});
}

/* Color of the state layer a hovered widget draws over on_surface */
static inline uint32_t test_hover_layer_color(const iui_context *ctx)
{
    return iui_state_layer(ctx->colors.on_surface,
                           iui_state_get_alpha(IUI_STATE_HOVERED));
}

/* Test Macros */

#define TEST(name)                             \
    do {                                       \
        g_tests_run++;                         \
        if (g_verbose)                         \
            printf("  [TEST] %s ... ", #name); \
    } while (0)

#define PASS()                \
    do {                      \
        g_tests_passed++;     \
        if (g_verbose)        \
            printf("PASS\n"); \
    } while (0)

#define FAIL(msg)                                   \
    do {                                            \
        g_tests_failed++;                           \
        printf("  [FAIL] %s: %s\n", __func__, msg); \
    } while (0)

#define ASSERT_TRUE(cond)            \
    do {                             \
        if (!(cond)) {               \
            FAIL(#cond " is false"); \
            return;                  \
        }                            \
    } while (0)

#define ASSERT_FALSE(cond)          \
    do {                            \
        if (cond) {                 \
            FAIL(#cond " is true"); \
            return;                 \
        }                           \
    } while (0)

#define ASSERT_EQ(a, b)         \
    do {                        \
        if ((a) != (b)) {       \
            FAIL(#a " != " #b); \
            return;             \
        }                       \
    } while (0)

#define ASSERT_NEAR(a, b, eps)         \
    do {                               \
        if (fabs((a) - (b)) > (eps)) { \
            FAIL(#a " not near " #b);  \
            return;                    \
        }                              \
    } while (0)

#define ASSERT_NOT_NULL(ptr)       \
    do {                           \
        if ((ptr) == NULL) {       \
            FAIL(#ptr " is NULL"); \
            return;                \
        }                          \
    } while (0)

#define ASSERT_NULL(ptr)               \
    do {                               \
        if ((ptr) != NULL) {           \
            FAIL(#ptr " is not NULL"); \
            return;                    \
        }                              \
    } while (0)

#define ASSERT_STR_EQ(a, b)            \
    do {                               \
        if (strcmp((a), (b)) != 0) {   \
            FAIL(#a " string != " #b); \
            return;                    \
        }                              \
    } while (0)

/* Test Window Setup/Teardown Macros
 *
 * Reduces boilerplate for tests that need a window context.
 *
 * Usage:
 *   static void test_foo(void) {
 *       BEGIN_TEST_WINDOW(foo);
 *       // ... test code using 'ctx' ...
 *       END_TEST_WINDOW();
 *   }
 *
 * Notes:
 * - Injects local variables: _test_buffer (void*), ctx (iui_context*)
 * - Do NOT use early 'return' in test body; it leaks _test_buffer
 * - For assertions that may fail, use ASSERT_* macros (they call return)
 *   only before any allocations, or accept the leak in failure paths
 */

/* Internal helper - do not use directly */
#define BEGIN_TEST_WINDOW_IMPL_(name, use_vec)                     \
    TEST(name);                                                    \
    void *_test_buffer = malloc(iui_min_memory_size());            \
    if (!_test_buffer) {                                           \
        FAIL("malloc failed");                                     \
        return;                                                    \
    }                                                              \
    iui_context *ctx = create_test_context(_test_buffer, use_vec); \
    if (!ctx) {                                                    \
        FAIL("create_test_context returned NULL");                 \
        free(_test_buffer);                                        \
        return;                                                    \
    }                                                              \
    iui_begin_frame(ctx, 1.0f / 60.0f);                            \
    iui_begin_window(ctx, "Test", 0, 0, 400, 300, 0)

#define BEGIN_TEST_WINDOW(name) BEGIN_TEST_WINDOW_IMPL_(name, false)
#define BEGIN_TEST_WINDOW_VEC(name) BEGIN_TEST_WINDOW_IMPL_(name, true)

#define END_TEST_WINDOW() \
    iui_end_window(ctx);  \
    iui_end_frame(ctx);   \
    free(_test_buffer);   \
    PASS()

/* ANSI color codes for terminal output */
#define ANSI_GREEN "\033[32m"
#define ANSI_RED "\033[31m"
#define ANSI_RESET "\033[0m"

/* Section tracking for grouped test output */
extern int g_section_failed;
extern const char *g_section_name;

#define SECTION_BEGIN(name)                \
    do {                                   \
        g_section_failed = g_tests_failed; \
        g_section_name = (name);           \
    } while (0)

#define SECTION_END()                                                \
    do {                                                             \
        if (g_tests_failed == g_section_failed)                      \
            printf("Test %-40s[ " ANSI_GREEN "OK" ANSI_RESET " ]\n", \
                   g_section_name);                                  \
        else                                                         \
            printf("Test %-40s[ " ANSI_RED "FAIL" ANSI_RESET " ]\n", \
                   g_section_name);                                  \
    } while (0)

/* Mock Renderer Functions (declarations) */

void mock_draw_box(iui_rect_t rect, float r, uint32_t color, void *user);
void mock_draw_text(float x,
                    float y,
                    const char *text,
                    uint32_t color,
                    void *user);
void mock_set_clip(uint16_t min_x,
                   uint16_t min_y,
                   uint16_t max_x,
                   uint16_t max_y,
                   void *user);
float mock_text_width(const char *text, void *user);

/* mock_text_width() that counts its calls in g_text_width_calls, for tests of
 * how often the library measures
 */
extern int g_text_width_calls;
float counting_text_width(const char *text, void *user);
void mock_draw_line(float x0,
                    float y0,
                    float x1,
                    float y1,
                    float width,
                    uint32_t color,
                    void *user);
void mock_draw_circle(float cx,
                      float cy,
                      float radius,
                      uint32_t fill,
                      uint32_t stroke,
                      float stroke_w,
                      void *user);
void mock_draw_arc(float cx,
                   float cy,
                   float radius,
                   float start,
                   float end,
                   float width,
                   uint32_t color,
                   void *user);
void reset_counters(void);

/* Text draw log
 *
 * Install test_log_draw_text as renderer.draw_text to record every string drawn
 * (truncated to 31 bytes) with its origin. Clear g_text_log_count to start
 * over; entries past TEST_TEXT_LOG_SIZE are dropped.
 */
#define TEST_TEXT_LOG_SIZE 64
typedef struct {
    float x, y;
    char text[32];
} test_text_entry;
extern test_text_entry g_text_log[TEST_TEXT_LOG_SIZE];
extern int g_text_log_count;
void test_log_draw_text(float x,
                        float y,
                        const char *text,
                        uint32_t color,
                        void *user);
/* Last logged entry whose text is @text, or NULL */
const test_text_entry *test_find_logged_text(const char *text);

/* Box draw log
 *
 * Install test_log_draw_box as renderer.draw_box to record the rect and color
 * of every box drawn, in order. Clear g_box_log_count to start over; entries
 * past TEST_BOX_LOG_SIZE are dropped.
 */
#define TEST_BOX_LOG_SIZE 256
typedef struct {
    iui_rect_t rect;
    uint32_t color;
} test_box_entry;
extern test_box_entry g_box_log[TEST_BOX_LOG_SIZE];
extern int g_box_log_count;
void test_log_draw_box(iui_rect_t rect, float r, uint32_t color, void *user);
/* Last logged box of @color, or a zero rect */
iui_rect_t test_last_box_of(uint32_t color);
/* Number of logged boxes of @color */
int test_count_boxes_of(uint32_t color);

/* True if a logged box at the origin covers at least @w x @h with a translucent
 * black fill: a scrim that dims what is behind it without hiding it
 */
bool test_scrim_logged(float w, float h);

/* Text clip capture
 *
 * Install test_capture_text_clip as renderer.draw_text to store in g_text_clip
 * (min x, min y, max x, max y) the clip in effect when the last text starting
 * with g_text_clip_first was drawn.
 */
extern char g_text_clip_first;
extern uint16_t g_text_clip[4];
void test_capture_text_clip(float x,
                            float y,
                            const char *text,
                            uint32_t color,
                            void *user);

/* Test Context Factory (declaration) */

iui_context *create_test_context(void *buffer, bool with_vector_prims);

/* A context over @base (renderer, vector) with a malloc'd buffer of
 * iui_min_memory_size() bytes, stored in @buffer for the caller to free, and a
 * 16-pixel font.
 *
 * Returns NULL, with *buffer NULL, on failure.
 */
iui_context *test_make_ctx(void **buffer, const iui_config_t *base);
void test_simulate_click(iui_context *ctx, float x, float y);

/* Checks, after iui_end_frame(), that the frame broke no call-sequence rule
 * (iui_get_status() != IUI_ERR_MISUSE). A capacity status is not a failure: a
 * scene may legitimately fill a table. On misuse it prints @what and the
 * detail, counts a failure, and returns false.
 */
bool test_frame_status_ok(const iui_context *ctx, const char *what);

/* Quick test context initialization (uses static buffer) */
static inline iui_context *test_init_context(void)
{
    /* Use union to force alignment to void* (C99 compliant) */
    static union {
        uint8_t buffer[65536];
        void *align_force;
    } u;

    memset(u.buffer, 0, sizeof(u.buffer));
    return create_test_context(u.buffer, false);
}

/* Get the bounds of the last widget rendered (approximated from last box) */
static inline iui_rect_t test_get_last_widget_bounds(void)
{
    return (iui_rect_t) {g_last_box_x, g_last_box_y, g_last_box_w,
                         g_last_box_h};
}

/* Test Suite Runners (declarations) */
void run_demo_tests(iui_context *ctx);
void run_init_tests(void);
void run_memory_tests(void);
void run_format_tests(void);
void run_bounds_tests(void);
void run_layout_tests(void);
void run_widget_tests(void);
void run_input_tests(void);
void run_animation_tests(void);
void run_theme_tests(void);
void run_style_tests(void);
void run_text_tests(void);
void run_vector_tests(void);
void run_blend_tests(void);
void run_span_tests(void);
void run_mock_accel_tests(void);
void run_cmdbuf_tests(void);
void run_cull_tests(void);
void run_flatten_tests(void);
void run_string_tests(void);
void run_state_machine_tests(void);
void run_new_component_tests(void);
void run_modal_tests(void);
void run_snackbar_tests(void);
void run_elevation_tests(void);
void run_scroll_tests(void);
void run_textfield_icon_tests(void);
void run_menu_tests(void);
void run_dialog_tests(void);
void run_slider_tests(void);
void run_chip_tests(void);
void run_loading_tests(void);
void run_fabmenu_tests(void);
void run_button_group_tests(void);
void run_toolbar_tests(void);
void run_spec_tests(void);
void run_behavior_tests(void);
void run_dynamic_color_tests(void);
void run_damage_tests(void);
void run_focus_tests(void);
void run_input_layer_tests(void);
void run_clip_tests(void);
void run_field_tracking_tests(void);
void run_overflow_tests(void);
void run_navigation_tests(void);
void run_bottom_sheet_tests(void);
void run_box_tests(void);
void run_overlay_click_tests(void);
void run_overlay_nesting_tests(void);
void run_render_cache_tests(void);
void run_core_input_tests(void);
void run_api_example_tests(void);
void run_port_tests(void);
void run_replay_tests(void);
void run_example_tests(void);
void run_panel_tests(void);

/* Draw a slider holding @value and return the value it leaves: for tests that
 * look at the value and have no variable to keep it in
 */
static inline float test_slider_value(iui_context *ctx,
                                      float value,
                                      float min,
                                      float max,
                                      float step,
                                      const iui_slider_options *options)
{
    iui_slider(ctx, &value, min, max, step, options);
    return value;
}

#endif /* TEST_COMMON_H */
