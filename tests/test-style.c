/*
 * Style Descriptor Tests
 *
 * iui_set_style() replaces the type scale, shape and spacing tokens of one
 * context. The defaults must draw exactly what a context draws without the
 * call, an override must reach only its own context, and a bad descriptor must
 * leave the context alone.
 */

#include <math.h>
#include "../src/internal.h"
#include "common.h"

/* One frame of widgets that read the type scale (styled text, the layout
 * advance it causes) and the spacing tokens (a dropdown's helper text), logged
 * through the renderer
 */
typedef struct {
    test_text_entry text[TEST_TEXT_LOG_SIZE];
    test_box_entry box[TEST_BOX_LOG_SIZE];
    int text_count, box_count;
} frame_log;

#if defined(CONFIG_MODULE_INPUT)
static void draw_scene(iui_context *ctx, frame_log *log)
{
    ctx->renderer.draw_box = test_log_draw_box;
    ctx->renderer.draw_text = test_log_draw_text;
    g_text_log_count = g_box_log_count = 0;

    static const char *const fruit[] = {"Apple", "Pear"};
    int selected = 0;
    iui_begin_frame(ctx, 1.f / 60.f);
    iui_begin_window(ctx, "W", 0, 0, 320, 400, IUI_WINDOW_PINNED);
    iui_text_styled(ctx, IUI_TEXT_HEADLINE_SMALL, IUI_ALIGN_LEFT, "Head");
    iui_text_styled(ctx, IUI_TEXT_BODY_SMALL, IUI_ALIGN_LEFT, "Body");
    iui_dropdown(ctx, &(iui_dropdown_options) {.options = fruit,
                                               .option_count = 2,
                                               .selected_index = &selected,
                                               .label = "Fruit",
                                               .helper_text = "Pick one"});
    iui_button(
        ctx, &(iui_button_options) {.label = "Go", .style = IUI_BUTTON_FILLED});
    iui_end_window(ctx);
    iui_end_frame(ctx);

    log->text_count = g_text_log_count;
    log->box_count = g_box_log_count;
    memcpy(log->text, g_text_log, sizeof(g_text_log));
    memcpy(log->box, g_box_log, sizeof(g_box_log));
}

static const test_text_entry *find_text(const frame_log *log, const char *text)
{
    for (int i = 0; i < log->text_count; i++)
        if (!strcmp(log->text[i].text, text))
            return &log->text[i];
    return NULL;
}

static bool same_frame(const frame_log *a, const frame_log *b)
{
    return a->text_count == b->text_count && a->box_count == b->box_count &&
           !memcmp(a->text, b->text, sizeof(a->text[0]) * a->text_count) &&
           !memcmp(a->box, b->box, sizeof(a->box[0]) * a->box_count);
}
#endif

static iui_style style_of(const iui_typography_scale *t,
                          const iui_shape_tokens *sh,
                          const iui_spacing_tokens *sp)
{
    return (iui_style) {.version = IUI_STYLE_VERSION,
                        .size = sizeof(iui_style),
                        .typography = t,
                        .shapes = sh,
                        .spacing = sp};
}

static const iui_spacing_tokens default_spacing = {0.f,  4.f,  8.f,  12.f,
                                                   16.f, 24.f, 32.f, 48.f};

/* The built-in defaults listed in docs/customization.md */
static void test_style_defaults_are_documented(void)
{
    TEST(style_defaults_are_documented);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);
    ASSERT_NEAR(ctx->typography.headline_small, 24.f, 0.f);
    ASSERT_NEAR(ctx->typography.label_small, 11.f, 0.f);
    ASSERT_NEAR(ctx->shapes.extra_large, 16.f, 0.f);
    ASSERT_NEAR(ctx->spacing.md, 16.f, 0.f);
    ASSERT_TRUE(
        !memcmp(&ctx->spacing, &default_spacing, sizeof(default_spacing)));
    ASSERT_TRUE(!memcmp(&ctx->typography, &iui_typography_scale_default,
                        sizeof(iui_typography_scale_default)));
    ASSERT_TRUE(!memcmp(&ctx->shapes, &iui_shape_tokens_default,
                        sizeof(iui_shape_tokens_default)));
    free(buffer);
    PASS();
}

#if defined(CONFIG_MODULE_INPUT)
/* Setting the defaults draws the same frame as never setting a style */
static void test_style_defaults_change_nothing(void)
{
    TEST(style_defaults_change_nothing);
    void *buffer_a = malloc(iui_min_memory_size());
    void *buffer_b = malloc(iui_min_memory_size());
    iui_context *plain = create_test_context(buffer_a, false);
    iui_context *styled = create_test_context(buffer_b, false);
    frame_log *a = malloc(sizeof(*a)), *b = malloc(sizeof(*b));
    ASSERT_TRUE(plain && styled && a && b);

    iui_style defaults = style_of(&iui_typography_scale_default,
                                  &iui_shape_tokens_default, &default_spacing);
    ASSERT_TRUE(iui_set_style(styled, &defaults));

    draw_scene(plain, a);
    draw_scene(styled, b);
    ASSERT_TRUE(a->text_count > 0 && a->box_count > 0);
    ASSERT_TRUE(same_frame(a, b));

    /* The same holds on the second frame, after state settled */
    draw_scene(plain, a);
    draw_scene(styled, b);
    ASSERT_TRUE(same_frame(a, b));

    free(a), free(b), free(buffer_a), free(buffer_b);
    PASS();
}

/* An override changes the draw of its own context and no other */
static void test_style_override_is_per_context(void)
{
    TEST(style_override_is_per_context);
    void *buffer_a = malloc(iui_min_memory_size());
    void *buffer_b = malloc(iui_min_memory_size());
    iui_context *base = create_test_context(buffer_a, false);
    iui_context *other = create_test_context(buffer_b, false);
    frame_log *before = malloc(sizeof(*before)),
              *after = malloc(sizeof(*after)),
              *untouched = malloc(sizeof(*untouched));
    ASSERT_TRUE(base && other && before && after && untouched);

    draw_scene(other, before);

    /* Larger headline: everything below it moves down */
    iui_typography_scale big = iui_typography_scale_default;
    big.headline_small = 40.f;
    iui_style type_only = style_of(&big, NULL, NULL);
    ASSERT_TRUE(iui_set_style(base, &type_only));
    draw_scene(base, after);
    const test_text_entry *body_a = find_text(after, "Body");
    const test_text_entry *body_b = find_text(before, "Body");
    ASSERT_TRUE(body_a && body_b);
#ifdef CONFIG_FEATURE_TYPOGRAPHY
    ASSERT_NEAR(body_a->y - body_b->y, (40.f - 24.f) * 1.2f, 0.01f);
#endif
    ASSERT_NEAR(base->typography.headline_small, 40.f, 0.f);
    /* The spacing stayed as it was */
    ASSERT_TRUE(
        !memcmp(&base->spacing, &default_spacing, sizeof(default_spacing)));

    /* The other context still draws the baseline */
    draw_scene(other, untouched);
    ASSERT_TRUE(same_frame(before, untouched));

    /* Wider spacing moves the dropdown's helper text (by the change of md) */
    iui_spacing_tokens wide = default_spacing;
    wide.md = 32.f;
    iui_style spacing_only = style_of(NULL, NULL, &wide);
    ASSERT_TRUE(iui_set_style(other, &spacing_only));
    draw_scene(other, after);
    const test_text_entry *help_a = find_text(after, "Pick one");
    const test_text_entry *help_b = find_text(before, "Pick one");
    ASSERT_TRUE(help_a && help_b);
    ASSERT_NEAR(help_a->x - help_b->x, 16.f, 0.01f);
    ASSERT_NEAR(help_a->y, help_b->y, 0.01f);
    ASSERT_NEAR(other->typography.headline_small, 24.f, 0.f);

    free(before), free(after), free(untouched);
    free(buffer_a), free(buffer_b);
    PASS();
}
#endif

/* Radii of the boxes a widget draws, recorded from its renderer call */
#if defined(CONFIG_MODULE_BASIC) && defined(CONFIG_MODULE_CONTAINER) && \
    defined(CONFIG_MODULE_INPUT) && defined(CONFIG_MODULE_SELECTION)
static float g_radii[64];
static int g_radius_count;

static void log_radius(iui_rect_t rect,
                       float radius,
                       uint32_t color,
                       void *user)
{
    (void) rect, (void) color, (void) user;
    if (g_radius_count < 64)
        g_radii[g_radius_count++] = radius;
}
#endif

typedef enum { W_BUTTON, W_CARD, W_CHIP, W_TEXTFIELD, W_COUNT } widget_kind;

#if defined(CONFIG_MODULE_BASIC) && defined(CONFIG_MODULE_CONTAINER) && \
    defined(CONFIG_MODULE_INPUT) && defined(CONFIG_MODULE_SELECTION)
/* The largest corner radius among the boxes of one widget, drawn alone */
static float widget_radius(iui_context *ctx, widget_kind kind)
{
    char text[16] = "";
    iui_edit_state edit = {0};
    iui_textfield_options field = {.style = IUI_TEXTFIELD_OUTLINED};
    ctx->renderer.draw_box = log_radius;
    iui_begin_frame(ctx, 1.f / 60.f);
    iui_begin_window(ctx, "W", 0, 0, 320, 400, IUI_WINDOW_PINNED);
    g_radius_count = 0;
    switch (kind) {
    case W_BUTTON:
        iui_button(ctx, &(iui_button_options) {.label = "Go",
                                               .style = IUI_BUTTON_FILLED});
        break;
    case W_CARD:
        iui_card_begin(ctx, 10, 10, 120, 80, IUI_CARD_FILLED);
        break;
    case W_CHIP:
        iui_chip(ctx, "Tag", IUI_CHIP_ASSIST, NULL, NULL);
        break;
    default:
        iui_textfield(ctx, text, sizeof(text), &edit, &field);
        break;
    }
    iui_end_window(ctx);
    iui_end_frame(ctx);
    float widest = 0.f;
    for (int i = 0; i < g_radius_count; i++)
        widest = fmaxf(widest, g_radii[i]);
    return widest;
}

/* Button, card, chip and text field read their corner radius from the shape
 * tokens of their own context; the defaults keep the built-in radius
 */
static void test_style_shape_tokens_reach_widgets(void)
{
    TEST(style_shape_tokens_reach_widgets);
    void *buffer_a = malloc(iui_min_memory_size());
    void *buffer_b = malloc(iui_min_memory_size());
    iui_context *styled = create_test_context(buffer_a, false);
    iui_context *plain = create_test_context(buffer_b, false);
    ASSERT_TRUE(styled && plain);

    float base[W_COUNT];
    for (int k = 0; k < W_COUNT; k++) {
        base[k] = widget_radius(styled, (widget_kind) k);
        ASSERT_TRUE(base[k] > 0.f);
    }
    ASSERT_TRUE(base[W_BUTTON] > 6.f); /* a pill taller than the override */
    ASSERT_NEAR(base[W_CHIP], 8.f, 0.f);

    iui_shape_tokens sharp = iui_shape_tokens_default;
    sharp.full = 6.f;
    sharp.large += 4.f;
    sharp.medium += 2.f;
    sharp.small = 0.f;
    iui_style shape_only = style_of(NULL, &sharp, NULL);
    ASSERT_TRUE(iui_set_style(styled, &shape_only));

    ASSERT_NEAR(widget_radius(styled, W_BUTTON), 6.f, 0.f);
    ASSERT_NEAR(widget_radius(styled, W_CARD), base[W_CARD] + 4.f, 0.f);
    ASSERT_NEAR(widget_radius(styled, W_CHIP), 10.f, 0.f);
    ASSERT_NEAR(widget_radius(styled, W_TEXTFIELD), base[W_TEXTFIELD] - 4.f,
                0.f);

    /* The other context keeps drawing the defaults */
    for (int k = 0; k < W_COUNT; k++)
        ASSERT_NEAR(widget_radius(plain, (widget_kind) k), base[k], 0.f);

    /* A radius never goes negative */
    iui_shape_tokens flat = iui_shape_tokens_default;
    flat.small = 0.f;
    flat.medium = 0.f;
    flat.large = 0.f;
    iui_style flat_style = style_of(NULL, &flat, NULL);
    ASSERT_TRUE(iui_set_style(styled, &flat_style));
    ASSERT_TRUE(widget_radius(styled, W_CHIP) >= 0.f);
    ASSERT_NEAR(widget_radius(styled, W_CHIP), 0.f, 0.f);

    free(buffer_a), free(buffer_b);
    PASS();
}
#endif

/* A NULL table keeps what the context has; shapes are stored as given */
static void test_style_null_tables_keep(void)
{
    TEST(style_null_tables_keep);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_shape_tokens sharp = iui_shape_tokens_default;
    sharp.medium = 2.f;
    iui_style shape_only = style_of(NULL, &sharp, NULL);
    ASSERT_TRUE(iui_set_style(ctx, &shape_only));
    ASSERT_NEAR(ctx->shapes.medium, 2.f, 0.f);
    ASSERT_TRUE(!memcmp(&ctx->typography, &iui_typography_scale_default,
                        sizeof(iui_typography_scale_default)));
    ASSERT_TRUE(
        !memcmp(&ctx->spacing, &default_spacing, sizeof(default_spacing)));

    /* An empty descriptor is valid and changes nothing */
    iui_style none = style_of(NULL, NULL, NULL);
    ASSERT_TRUE(iui_set_style(ctx, &none));
    ASSERT_NEAR(ctx->shapes.medium, 2.f, 0.f);
    free(buffer);
    PASS();
}

/* A descriptor that is refused leaves every token as it was */
static void test_style_rejects_bad_input(void)
{
    TEST(style_rejects_bad_input);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    iui_typography_scale good = iui_typography_scale_default;
    good.body_medium = 20.f;
    iui_style ok = style_of(&good, NULL, NULL);
    ASSERT_FALSE(iui_set_style(NULL, &ok));
    ASSERT_FALSE(iui_set_style(ctx, NULL));

    iui_style wrong_version = ok;
    wrong_version.version = 0;
    ASSERT_FALSE(iui_set_style(ctx, &wrong_version));
    wrong_version.version = IUI_STYLE_VERSION + 1;
    ASSERT_FALSE(iui_set_style(ctx, &wrong_version));
    iui_style short_size = ok;
    short_size.size = sizeof(iui_style) - 1;
    ASSERT_FALSE(iui_set_style(ctx, &short_size));
    ASSERT_NEAR(ctx->typography.body_medium, 14.f, 0.f);

    /* A bad value in any table refuses the whole descriptor, even when the
     * other tables are fine
     */
    iui_typography_scale zero_role = good;
    zero_role.label_small = 0.f;
    iui_typography_scale nan_role = good;
    nan_role.title_large = NAN;
    iui_typography_scale inf_unused = good;
    inf_unused.display_large = INFINITY;
    iui_shape_tokens negative = iui_shape_tokens_default;
    negative.small = -1.f;
    iui_spacing_tokens huge = default_spacing;
    huge.xl = INFINITY;
    iui_typography_scale too_big = good;
    too_big.body_large = 1e30f;
    const iui_style bad[] = {
        style_of(&zero_role, NULL, NULL),  style_of(&nan_role, NULL, NULL),
        style_of(&inf_unused, NULL, NULL), style_of(&good, &negative, NULL),
        style_of(&good, NULL, &huge),      style_of(&too_big, NULL, NULL),
    };
    for (size_t i = 0; i < sizeof(bad) / sizeof(bad[0]); i++) {
        ASSERT_FALSE(iui_set_style(ctx, &bad[i]));
        ASSERT_NEAR(ctx->typography.body_medium, 14.f, 0.f);
    }
    ASSERT_TRUE(!memcmp(&ctx->shapes, &iui_shape_tokens_default,
                        sizeof(iui_shape_tokens_default)));
    ASSERT_TRUE(
        !memcmp(&ctx->spacing, &default_spacing, sizeof(default_spacing)));

    /* The display and headline sizes may stay 0 (they have no role) */
    ASSERT_TRUE(iui_set_style(ctx, &ok));
    ASSERT_NEAR(ctx->typography.body_medium, 20.f, 0.f);
    free(buffer);
    PASS();
}

void run_style_tests(void)
{
    SECTION_BEGIN("Style Descriptor");
    test_style_defaults_are_documented();
#if defined(CONFIG_MODULE_INPUT)
    test_style_defaults_change_nothing();
    test_style_override_is_per_context();
#endif
#if defined(CONFIG_MODULE_BASIC) && defined(CONFIG_MODULE_CONTAINER) && \
    defined(CONFIG_MODULE_INPUT) && defined(CONFIG_MODULE_SELECTION)
    test_style_shape_tokens_reach_widgets();
#endif
    test_style_null_tables_keep();
    test_style_rejects_bad_input();
    SECTION_END();
}
