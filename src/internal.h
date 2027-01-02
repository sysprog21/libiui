/*
 * iui_internal.h - Internal shared declarations
 *
 * This header is NOT part of the public API. It provides shared types,
 * structures, and helper functions used across the modular source files.
 *
 * Module dependency graph:
 *   core -> layout -> draw -> icons -> basic/input/container/modal -> complex
 */

#ifndef IUI_INTERNAL_H
#define IUI_INTERNAL_H

#include <math.h>
#include <stdarg.h>
#include <stddef.h>
#include <string.h>

#include <iui_config.h>
#ifdef CONFIG_FEATURE_PRINTF
#include <stdio.h>
#endif
#include "font.h"
#include "iui.h"

/* MD3 Validation - functions always available for tests */
#include "md3-validate.h"

/* Mathematical constants */
#ifndef IUI_PI
#define IUI_PI 3.14159265358979323846f
#endif

/* Scroll */
#ifndef IUI_SCROLLBAR_W
#define IUI_SCROLLBAR_W 8.f /* vertical scrollbar width in pixels */
#endif

/* Slider state encoding constants (shared by basic.c and core.c). Bit 31
 * distinguishes drag (0) from animation (1) states. Bits 0-30 store the masked
 * slider_id for identity comparison.
 *
 * These constants MUST be used consistently by iui_register_slider() and
 * iui_field_tracking_frame_end(), which compare masked IDs.
 */
#define IUI_SLIDER_ANIM_FLAG 0x80000000u
#define IUI_SLIDER_ID_MASK 0x7FFFFFFFu

/* Mask slider ID to 31 bits, handling zero-ID edge case. If hash is 0 or
 * 0x80000000, masked result would be 0 (treated as "no slider"). We return 1 in
 * that case to ensure valid IDs are always non-zero.
 */
static inline uint32_t iui_slider_masked_id(uint32_t slider_id)
{
    uint32_t masked = slider_id & IUI_SLIDER_ID_MASK;
    return masked ? masked : 1u;
}

/* Font rendering constants
 *
 * Vector font glyph coords are in 1/64 units relative to font_height.
 * IUI_FONT_UNITS_PER_EM defines this scale factor. Runtime guards in core.c
 * protect against invalid (zero/negative) values.
 */
#ifndef IUI_FONT_UNITS_PER_EM
#define IUI_FONT_UNITS_PER_EM 64.f
#endif

/* Rows the glyph bodies span in glyph units: the tallest ascent (50) and the
 * deepest descent (14) of the built-in font. tests/vtext-bound.h checks that no
 * glyph point lies outside, so a change of the glyph data cannot pass unseen.
 */
#define IUI_FONT_EXTENT_UNITS 64.f
#ifndef IUI_FONT_PEN_WIDTH_DIVISOR
/* pen = font_height / 32 (finer strokes) */
#define IUI_FONT_PEN_WIDTH_DIVISOR 32.f
#endif
#ifndef IUI_FONT_PEN_WIDTH_MIN
/* minimum pen width for HiDPI legibility */
#define IUI_FONT_PEN_WIDTH_MIN 0.75f
#endif
#ifndef IUI_FONT_SIDE_BEARING_MIN
#define IUI_FONT_SIDE_BEARING_MIN 0.6f /* minimum margin as scale factor */
#endif
#ifndef IUI_FONT_SIDE_BEARING_EXTRA
#define IUI_FONT_SIDE_BEARING_EXTRA 0.4f /* additional margin */
#endif

/* Touch target expansion helpers
 *
 * MD3 requires minimum 48dp touch targets for accessibility. These helpers
 * expand a rect to meet touch target requirements.
 */
static inline void iui_expand_touch_target_h(iui_rect_t *r, float min_height)
{
    if (r->height < min_height) {
        float expand = (min_height - r->height) * 0.5f;
        r->y -= expand;
        r->height = min_height;
    }
}

static inline void iui_expand_touch_target(iui_rect_t *r, float min_size)
{
    if (r->width < min_size) {
        r->x -= (min_size - r->width) * 0.5f;
        r->width = min_size;
    }
    iui_expand_touch_target_h(r, min_size);
}

/* State layer helpers (opacity values defined in iui-spec.h) */

/* Check if component state is interactive (hovered or pressed) */
static inline bool iui_state_is_interactive(iui_state_t state)
{
    return state == IUI_STATE_HOVERED || state == IUI_STATE_PRESSED;
}

/* Get state layer alpha for hover/press states (common widget pattern) */
static inline uint8_t iui_state_get_alpha(iui_state_t state)
{
    switch (state) {
    case IUI_STATE_HOVERED:
        return IUI_STATE_HOVER_ALPHA;
    case IUI_STATE_PRESSED:
        return IUI_STATE_PRESS_ALPHA;
    case IUI_STATE_FOCUSED:
        return IUI_STATE_FOCUS_ALPHA;
    case IUI_STATE_DRAGGED:
        return IUI_STATE_DRAG_ALPHA;
    case IUI_STATE_DISABLED:
        return IUI_STATE_DISABLE_ALPHA;
    default:
        return 0;
    }
}

typedef struct {
    float x, y;
} iui_vec2;

typedef struct {
    uint32_t id;
    iui_vec2 pos;
    float width, height;
    float min_width, min_height;
    uint32_t options;
    int layer_id; /* input layer its content is drawn in */
} iui_window;

typedef struct {
    float value_key0, value_key1;
    float t;
    void *widget;
    uint32_t button_id;
} iui_animation;

typedef struct {
    iui_rect_t stack[IUI_CLIP_STACK_SIZE];
    int depth;
} iui_clip_state;

/* Blocking region registered by a non-modal surface (standard sheet, drawer or
 * window). Regions are read one frame later, so the bounds a surface drew last
 * frame shield whatever is rendered beneath it this frame. A window's region
 * blocks only the content of windows drawn before it, not content drawn outside
 * any window.
 */
typedef struct {
    iui_rect_t bounds; /* Area the surface covers */
    int layer_id;      /* Stable ID of the surface layer that owns it */
    int modal;         /* modal.rendering when registered (0 = none) */
    bool window;       /* registered by iui_begin_window() */
} iui_block_region_t;

/* Input layer state (internal, managed by context)
 *
 * A layer is a non-modal surface currently being drawn. Its ID is owned by the
 * surface state (e.g. iui_bottom_sheet_state.layer_id), so it stays the same
 * from frame to frame and last frame's regions can be matched against the layer
 * drawing now. Modal overlays do not use layers; they block input through the
 * modal owner stack (iui_modal_state). A layer drawn inside a modal's content
 * blocks only that content, so its regions record the modal drawing it.
 */
typedef struct {
    /* Double-buffered regions: write to current, read from previous */
    iui_block_region_t regions[2][IUI_MAX_BLOCKING_REGIONS];
    int region_count[2]; /* Count per buffer */
    int current_buffer;  /* 0 or 1, swapped each frame */

    /* Surfaces being drawn: each ID with the modal.rendering at its push */
    struct {
        int id, modal;
    } layer_stack[IUI_MAX_INPUT_LAYERS];
    int layer_depth;   /* Current stack depth */
    int next_layer_id; /* Last ID handed out */
} iui_layer_state_t;

/* Maximum number of modal owners open at once. Nesting is shallow in practice
 * (e.g. a dropdown inside a full-screen dialog), so a small fixed stack keeps
 * the context size bounded.
 */
#define IUI_MODAL_STACK_DEPTH 4

/* One open modal overlay. Built-in overlays are identified by their state
 * pointer; user modals (IUI_OVERLAY_MODAL) have a NULL owner and are identified
 * by the hash of their name.
 *
 * A left click acts on the owner only if it was pressed in a later frame than
 * the one the owner opened in (see iui_context.left_press_frame): the press
 * that opened an overlay, and the release of that press, never act on it.
 */
typedef struct {
    const void *owner;   /* built-in overlay instance, NULL for user modal */
    uint32_t id;         /* hash of a user modal's name, 0 for built-ins */
    uint32_t open_frame; /* input_frame when it opened */
    int parent;          /* 1-based slot it was opened inside, 0 = none */
    int prev_rendering;  /* modal.rendering to restore when it ends */
    /* The left click released this frame was pressed, or released, on its
     * content
     */
    bool pressed_inside, released_inside;
    bool renewed; /* began this frame */
} iui_modal_entry;

/* Modal owner stack, ordered by opening time. An owner opened while another
 * owner's content is being drawn is nested in it (parent); one opened from
 * outside any modal is a top-level sibling. Only the top owner's content
 * receives input; every owner below it, and everything outside the modals, is
 * blocked.
 */
typedef struct {
    iui_modal_entry stack[IUI_MODAL_STACK_DEPTH];
    int depth;     /* number of open owners, 0 = no modal */
    int rendering; /* 1-based slot of the owner drawing now, 0 = none */
} iui_modal_state;

typedef struct {
    uint16_t minx, miny, maxx, maxy;
} iui_clip_rect;

typedef struct {
    int cols, current_col;   /* number of columns, current column index */
    float cell_w, cell_h;    /* cell width and height */
    float pad;               /* padding between cells */
    float start_x, start_y;  /* starting position */
    iui_rect_t saved_layout; /* parent layout to restore */
    float saved_row_height;  /* row_height before grid overwrite */
    unsigned cell_draws;     /* draw_count when the current cell began */
    int box_level;           /* box_depth when the grid began */
} iui_grid_state;

/* The box members of iui_layout_opts_t that a box entry keeps */
typedef struct {
    iui_direction_t direction;
    int child_count;
    const iui_sizing_t *sizes;
    float cross, gap;
    iui_padding_t padding;
    iui_cross_align_t align;
} iui_box_config_t;

typedef struct {
    iui_box_config_t config;
    float origin_x, origin_y;                /* content area origin */
    float content_w, content_h;              /* available content area */
    float computed[IUI_MAX_LAYOUT_CHILDREN]; /* resolved main-axis sizes */
    int child_index;                         /* current child */
    float next_pos;                          /* cursor along main axis */
    float resolved_cross;                    /* cross-axis size used at begin */
    iui_rect_t saved_layout;                 /* parent layout to restore */
} iui_box_entry_t;

/* Performance optimization structures */

/* Per-frame ink-bounds tracking: union bounding box of all draw calls, each
 * clipped to the clip rect active at the call. Backend can use this to blit
 * only the drawn region instead of the full framebuffer. Reset each frame in
 * iui_begin_frame().
 */
typedef struct {
    float min_x, min_y, max_x, max_y;
    float clip_x0, clip_y0, clip_x1, clip_y1; /* clip applied to draw calls */
    bool valid; /* false = no draw calls this frame */
    bool enabled;
} iui_ink_bounds_t;

#if IUI_TEXT_CACHE_SIZE > 0
/* Text width cache entry */
typedef struct {
    uint32_t hash; /* never 0 */
    char text[IUI_TEXT_CACHE_KEY_SIZE];
    /* vector font size at cache time (prevents cross-size poisoning) */
    float font_height;
    float width;    /* cached width */
    uint16_t frame; /* cache frame of the last use (wraps) */
} iui_text_cache_entry;

/* Text width cache state: a hash index over the entries (see draw.c) */
typedef struct {
    iui_text_cache_entry entries[IUI_TEXT_CACHE_SIZE];
    uint8_t index[IUI_TEXT_CACHE_INDEX_SIZE]; /* entry + 1, 0 = empty slot */
    int hits, misses;                         /* statistics */
    uint16_t frame;                           /* frames ended, wraps */
    uint8_t count;                            /* entries in use */
    uint8_t hand;                             /* next eviction candidate */
    bool full; /* every entry is in use by this frame */
    bool enabled;
} iui_text_cache_state;
#endif /* IUI_TEXT_CACHE_SIZE > 0 */

/* Per-frame tracking of the focused text field and the active slider - prevents
 * stale state for conditionally hidden widgets (see core.c).
 */
typedef struct {
    const void *edit_at_begin; /* focused_edit when the frame began */
    uint32_t slider_at_begin;  /* masked active slider when the frame began */
    bool edit_seen;            /* the focused field was drawn this frame */
    bool slider_seen;          /* the active slider was drawn this frame */
} iui_field_tracking;

#ifdef IUI_MD3_RUNTIME_VALIDATION
/* MD3 runtime validation types (see "MD3 Runtime Validation" below) */

/* Maximum tracked components per frame for validation */
#ifndef IUI_MD3_MAX_TRACKED
#define IUI_MD3_MAX_TRACKED 64
#endif

/* Component type identifiers for tracking */
typedef enum {
    IUI_MD3_COMP_BUTTON,
    IUI_MD3_COMP_FAB_SMALL,
    IUI_MD3_COMP_FAB,
    IUI_MD3_COMP_FAB_LARGE,
    IUI_MD3_COMP_CHIP,
    IUI_MD3_COMP_TEXTFIELD,
    IUI_MD3_COMP_SWITCH,
    IUI_MD3_COMP_SLIDER,
    IUI_MD3_COMP_TAB,
    IUI_MD3_COMP_CHECKBOX,
    IUI_MD3_COMP_RADIO,
    IUI_MD3_COMP_SEGMENTED,
    IUI_MD3_COMP_SEARCH_BAR,
    IUI_MD3_COMP_SIDE_SHEET,
    IUI_MD3_COMP_CAROUSEL,
    IUI_MD3_COMP_NAV_RAIL,
    IUI_MD3_COMP_NAV_RAIL_INDICATOR,
    IUI_MD3_COMP_NAV_DRAWER,
    IUI_MD3_COMP_NAV_BAR,
    IUI_MD3_COMP_BOTTOM_APP_BAR,
    IUI_MD3_COMP_MENU,
    IUI_MD3_COMP_LIST_ITEM_ONE_LINE,
    IUI_MD3_COMP_LIST_ITEM_TWO_LINE,
    IUI_MD3_COMP_LIST_ITEM_THREE_LINE,
    IUI_MD3_COMP_SNACKBAR,
    IUI_MD3_COMP_CARD,
    IUI_MD3_COMP_DIALOG,
    IUI_MD3_COMP_BOTTOM_SHEET,
    IUI_MD3_COMP_TOOLTIP,
    IUI_MD3_COMP_BANNER,
    IUI_MD3_COMP_LOADING_INDICATOR,
    IUI_MD3_COMP_BUTTON_GROUP,
    IUI_MD3_COMP_TOOLBAR_DOCKED,
    IUI_MD3_COMP_TOOLBAR_FLOATING,
    IUI_MD3_COMP_SPLIT_BUTTON,
    IUI_MD3_COMP_FAB_MENU_ITEM,
    IUI_MD3_COMP_SLIDER_TICK,
    IUI_MD3_COMP_COUNT
} iui_md3_comp_type_t;

/* Tracked component instance for validation */
typedef struct {
    iui_md3_comp_type_t type;
    iui_rect_t bounds;   /* Rendered bounds */
    float corner_radius; /* Applied corner radius */
    md3_violation_t violations;
} iui_md3_tracked_t;

/* Per-frame MD3 validation state, one per context */
typedef struct {
    iui_md3_tracked_t components[IUI_MD3_MAX_TRACKED];
    int count;
    int total_violations;
} iui_md3_validation_state_t;
#endif /* IUI_MD3_RUNTIME_VALIDATION */

/* High-water marks of the fixed tables (iui_get_memory_stats). The window table
 * only grows, so its mark is read from num_windows.
 */
typedef struct {
    uint32_t box_depth, focus_widgets, frame_ids, clip_depth, id_depth,
        input_layers, blocking_regions, modal_depth, text_cache_entries;
} iui_memory_marks;

/* Raise @peak to @value */
static inline void iui_mark(uint32_t *peak, int value)
{
    if (value > 0 && (uint32_t) value > *peak)
        *peak = (uint32_t) value;
}

/* Memory accounting: the context members that count toward a named category.
 * Every member not listed belongs to the core category, so each byte of the
 * context is in exactly one category. X(category, member) names a field of
 * iui_memory_stats_t and a member of the context.
 */
#if IUI_TEXT_CACHE_SIZE > 0
#define IUI_ACCOUNT_TEXT_CACHE(X) X(text_cache, text_cache)
#else
#define IUI_ACCOUNT_TEXT_CACHE(X)
#endif
#ifdef IUI_MD3_RUNTIME_VALIDATION
#define IUI_ACCOUNT_VALIDATION(X) X(other, md3)
#else
#define IUI_ACCOUNT_VALIDATION(X)
#endif
#ifdef CONFIG_FEATURE_DAMAGE
#define IUI_ACCOUNT_DAMAGE(X) X(other, damage)
#else
#define IUI_ACCOUNT_DAMAGE(X)
#endif
#define IUI_CONTEXT_ACCOUNTED(X)   \
    IUI_ACCOUNT_TEXT_CACHE(X)      \
    X(focus_tables, focus_order)   \
    X(focus_tables, focus_keys)    \
    X(focus_tables, focus_windows) \
    X(focus_tables, focus_centers) \
    X(focus_tables, frame_ids)     \
    X(layer_stacks, clip)          \
    X(layer_stacks, id_stack)      \
    X(layer_stacks, box_stack)     \
    X(layer_stacks, input_layer)   \
    X(layer_stacks, modal)         \
    X(windows, windows)            \
    X(windows, surface)            \
    X(other, string_buffer)        \
    X(other, field_tracking)       \
    X(other, marks)                \
    IUI_ACCOUNT_DAMAGE(X)          \
    IUI_ACCOUNT_VALIDATION(X)

/* Full iui_context definition
 *
 * Layout optimized for cache locality based on access frequency analysis.
 * Fields grouped: HOT (>100) -> WARM (20-100) -> COOL (<20) -> COLD (arrays).
 * Padding minimized by ordering: pointers -> size_t -> int -> float -> bool.
 */

struct iui_context {
    /* HOT PATH - Rendering (accessed every widget) */
    iui_renderer_t renderer;
    iui_theme_t colors;
    iui_rect_t layout;

    /* IUI_RENDERER_CAP_* bits (low 32) set by iui_set_renderer_ext; it sits
     * here to fill the padding before the pointer, so the context does not grow
     */
    uint32_t renderer_caps;
    iui_window *current_window;
    float font_height, padding, row_height, corner, delta_time;

    /* HOT PATH - Input (accessed every frame) */
    iui_vec2 mouse_pos;
    int key_pressed, char_input;
    uint8_t mouse_pressed, mouse_held, mouse_released, modifiers;
    bool suppress_left_release;

    /* A left release this frame came before its left press: it ends an earlier
     * click. Kept until the frame ends, also when the new press is released in
     * the same frame.
     */
    bool left_release_first;
    iui_vec2 left_press_pos; /* pointer position at the latest left press */
    /* Press position of the left click released this frame. It differs from
     * left_press_pos when a release and the next press share a frame.
     */
    iui_vec2 left_release_press_pos;
    iui_vec2 left_release_pos; /* pointer position at the latest left release */

    /* Frames ended so far, and the value it had when the latest left press
     * arrived and when the press released this frame arrived. Input delivered
     * between frames belongs to the next one.
     */
    uint32_t input_frame, left_press_frame, left_release_frame;

    /* WARM PATH - Modal and Input Layer */
    iui_modal_state modal;
    iui_layer_state_t input_layer;

    /* WARM PATH - Animation and Interaction */
    iui_animation animation;
    uint32_t hovered_button_id; /* button showing its hover layer */
    iui_window *dragging_window;
    iui_vec2 dragging_offset;

    /* WARM PATH - Text Editing (ptr -> size_t -> float to avoid padding) */
    const void *focused_edit; /* buffer of the focused text field */
    size_t selection_start;

    /* Time since init in units of 2^-32 s, advanced by iui_begin_frame(): the
     * time base of the indeterminate progress indicators, which no input
     * resets. Integer ticks keep sub-microsecond steps for over a century
     * without floating-point arithmetic wider than float.
     */
    uint64_t progress_clock;
    float cursor_blink;

    /* WARM PATH - Clipping */
    iui_clip_state clip;

    /* WARM PATH - Focus System (counters only, arrays moved to COLD) */
    uint32_t focused_widget_id;
    uint32_t focused_key; /* name key (iui_label_id) of the focused widget */
    /* First widget this frame with focused_key but another ID in the focused
     * widget's window (0 = none), for a focused widget whose ID changed when
     * the layout moved it
     */
    uint32_t focus_key_match;
    uint16_t focus_window; /* window tag of the focused widget, if known */
    int focus_count, focus_index, focus_navigation_direction;
    int focus_move; /* iui_focus_direction asked for this frame, 0 for none */
    int frame_id_count; /* IDs stored in frame_ids */
    /* Primitives drawn so far (wrapping), so a grid tells whether its current
     * cell holds anything
     */
    unsigned draw_count;
#ifdef IUI_TEST_HOOKS
    bool no_clip_cull; /* draw what the clip hides too (differential tests) */
#endif

    /* COOL PATH - Layout Systems */
    iui_grid_state grid;
    iui_table_state *table; /* the open table, or NULL */
    int table_level;        /* box_depth when the table began */
    iui_box_entry_t box_stack[IUI_MAX_LAYOUT_DEPTH];
    int box_depth; /* 0 = no active box */
    float
        window_content_min_width; /* Max content width requirement this frame */

    /* COOL PATH - Layout Mode Flags (grouped to avoid per-struct padding) */
    bool in_grid, focus_navigation_pending, focus_by_name_pending,
        appbar_active;
    bool focus_seen; /* the focused widget's ID was registered this frame */
    /* Focus moved at the end of the last frame: the widget that took it is
     * brought into view by the scroll region it is drawn in
     */
    bool focus_reveal;

    /* The scroll region that iui_scroll_end() moves by the offset to show the
     * focused widget
     */
    iui_scroll_state *reveal_scroll;
    float reveal_dx, reveal_dy;
    bool focus_window_known;  /* focus_window is set */
    bool focus_key_ambiguous; /* more than one widget matched focus_key_match */

    /* COOL PATH - Widget-Specific State */
    struct {
        uint32_t active_id;
        float drag_offset, anim_start_x, anim_target_x, anim_t;
    } slider;

    struct {
        uint32_t icon_color;
        int action_count;
        float action_x, bar_y, bar_height;
    } appbar;

    float dropdown_scroll; /* scroll offset of the open dropdown menu */

    /* Rich tooltip kept open while the pointer moves from its anchor onto it:
     * the widget ID of the tooltip shown last frame and the area covering its
     * anchor row and the tooltip.
     */
    struct {
        uint32_t id;
        iui_rect_t hold;
    } rich_tooltip;

    /* COOL PATH - Scroll State */
    iui_scroll_state *active_scroll;
    iui_scroll_state *scroll_dragging;
    iui_rect_t scroll_viewport;
    float scroll_content_start_x, scroll_content_start_y,
        scroll_content_start_width;
    float scroll_wheel_dx, scroll_wheel_dy, scroll_drag_offset;

    /* COLD PATH - Typography and Token Systems */
    const iui_vector_t *vector;
    bool (*renderer_overflowed)(void *user); /* ext drop report, or NULL */
    void (*renderer_text_vec)(float x,
                              float y,
                              const char *text,
                              float font_height,
                              int ascent,
                              uint32_t color,
                              void *user); /* ext vector text, or NULL */
    iui_typography_scale typography;
    iui_shape_tokens shapes;
    iui_spacing_tokens spacing;
    int font_ascent; /* Built-in glyph units */

    /* COLD PATH - Accessibility */
    iui_a11y_callbacks a11y_callbacks;

    /* COLD PATH - Window Management */
    iui_window windows[IUI_MAX_WINDOWS];
    struct {
        iui_window window; /* content area acting as the current window */
        iui_window *saved_window;
        iui_rect_t saved_layout;
        int saved_clip_depth; /* window_clip_depth before begin */
        /* Scroll region the surface was begun in, suspended while it draws */
        iui_scroll_state *saved_scroll;
        iui_table_state *saved_table; /* the caller's open table */
        iui_rect_t saved_scroll_viewport;
        float saved_scroll_start[3]; /* scroll_content_start_x/y/width */
        bool active;
    } surface; /* full-screen surface content (see dialog.c) */
    iui_window *resizing_window;
    uint32_t num_windows;
    float window_title_min_width;
    int window_clip_depth;

    /* COLD PATH - Large Arrays (focus navigation and widget IDs) */
    uint32_t focus_order[IUI_MAX_FOCUSABLE_WIDGETS];
    uint32_t focus_keys[IUI_MAX_FOCUSABLE_WIDGETS]; /* name key per entry */
    uint16_t
        focus_windows[IUI_MAX_FOCUSABLE_WIDGETS]; /* window tag per entry */
    /* Center (x, y) per entry in whole pixels, for moving focus by direction */
    int16_t focus_centers[IUI_MAX_FOCUSABLE_WIDGETS][2];

    /* Widget IDs drawn this frame: an open-addressed set (0 = empty slot), so
     * telling a repeated ID apart costs the same however many widgets came
     * before it
     */
    uint32_t frame_ids[IUI_FRAME_ID_SLOTS];

    /* COLD PATH - Error reporting: first error of the frame */
    iui_status status;
    iui_status_detail_t status_detail;

    /* COLD PATH - ID Stack and String Buffer */
    uint32_t id_stack[IUI_ID_STACK_SIZE];
    int id_stack_index;
    char string_buffer[IUI_STRING_BUFFER_SIZE];

    /* PERFORMANCE SYSTEMS - Optimization Caches */
    iui_ink_bounds_t ink_bounds;
#if IUI_TEXT_CACHE_SIZE > 0
    iui_text_cache_state text_cache;
#endif
    iui_field_tracking field_tracking;
    iui_memory_marks marks;

#ifdef CONFIG_FEATURE_DAMAGE
    /* Damage rectangles: whole pixels on the screen, none covering another */
    struct {
        iui_rect_t rect[IUI_MAX_DAMAGE_RECTS];
        size_t count;
        float screen_w, screen_h; /* 0: damage is not tracked */
    } damage;
#endif

#ifdef IUI_MD3_RUNTIME_VALIDATION
    /* MD3 runtime validation of this context's frame */
    iui_md3_validation_state_t md3;
#endif
};

/* Inline helper functions */

static inline iui_vec2 iui_vec2_sub(iui_vec2 a, iui_vec2 b)
{
    return (iui_vec2) {a.x - b.x, a.y - b.y};
}

static inline iui_vec2 iui_vec2_add(iui_vec2 a, iui_vec2 b)
{
    return (iui_vec2) {a.x + b.x, a.y + b.y};
}

static inline bool in_rect(const iui_rect_t *rect, iui_vec2 pos)
{
    return ((pos.x >= rect->x) && (pos.x < rect->x + rect->width) &&
            (pos.y >= rect->y) && (pos.y < rect->y + rect->height));
}

static inline void expand_rect(iui_rect_t *rect, float amount)
{
    rect->x -= amount, rect->y -= amount;
    rect->width += amount * 2.f, rect->height += amount * 2.f;
}

static inline float lerp_float(float a, float b, float t)
{
    return fmaf(b - a, t, a);
}

static inline float clamp_float(float min_value, float max_value, float f)
{
    return fminf(max_value, fmaxf(min_value, f));
}

/* Easing functions */
static inline float ease_in_quad(float x)
{
    return x * x;
}

static inline float ease_in_cubic(float x)
{
    return x * x * x;
}

static inline float ease_impulse(float x)
{
    return ease_in_cubic(sinf(x * IUI_PI));
}

static inline float ease_in_expo(float x)
{
    return (x == 0.f) ? 0.f : powf(2.f, 10.f * x - 10.f);
}

static inline float ease_out_back(float x)
{
    const float c1 = 0.8f;
    const float c3 = c1 + 1.f;
    return 1.f + c3 * ease_in_cubic(x - 1.f) + c1 * ease_in_quad(x - 1.f);
}

/* Safe float-to-uint16 conversion with clamping. Prevents overflow when
 * converting large coordinates to clip rect values.
 */
static inline uint16_t iui_float_to_u16(float v)
{
    if (!(v > 0.f))
        return 0;
    if (v >= (float) UINT16_MAX)
        return UINT16_MAX;
    return (uint16_t) (v + 0.5f);
}

/* Input is blocked when a modal is open and the content being drawn does not
 * belong to the top owner: either no owner is drawing, or a parent owner is
 * drawing while a nested overlay is open above it.
 */
static inline bool iui_modal_blocks_input(const iui_context *ctx)
{
    return ctx->modal.depth > 0 && ctx->modal.rendering != ctx->modal.depth;
}

/* The current left press may act on the content drawn now: no modal owner is
 * drawing, or the press came in a later frame than the drawing owner opened in.
 * The press that opens an overlay never also acts on its content.
 */
static inline bool iui_modal_press_armed(const iui_context *ctx)
{
    const iui_modal_state *m = &ctx->modal;
    return m->rendering == 0 ||
           m->stack[m->rendering - 1].open_frame != ctx->left_press_frame;
}

/* @buffer is the focused text field and takes input now. A field covered by a
 * modal keeps its focus for when the modal closes, but takes no keys and
 * ignores presses meant for the modal.
 */
static inline bool iui_edit_has_focus(const iui_context *ctx,
                                      const void *buffer)
{
    return ctx->focused_edit == buffer && !iui_modal_blocks_input(ctx);
}

/* The left button still drives a drag of the content drawn now: it is held and
 * no modal has since opened over that content. Drags stop as soon as a modal
 * covers them, as new presses there are already blocked.
 */
static inline bool iui_drag_held(const iui_context *ctx)
{
    return (ctx->mouse_held & IUI_MOUSE_LEFT) && !iui_modal_blocks_input(ctx);
}

/* Core internal functions (core.c) */

/* 32-bit FNV-1a parameters: the hash of no bytes, and the prime each byte is
 * multiplied in with
 */
#define IUI_FNV_OFFSET_BASIS 0x811c9dc5u
#define IUI_FNV_PRIME 0x01000193u

/* Append bytes to an FNV-1a hash. */
static inline uint32_t iui_hash_extend(uint32_t hash,
                                       const void *data,
                                       size_t length)
{
    const unsigned char *bytes = data;
    for (size_t i = 0; i < length; ++i)
        hash = (hash ^ bytes[i]) * IUI_FNV_PRIME;
    return hash;
}

static inline uint32_t iui_hash(const void *data, size_t length)
{
    return iui_hash_extend(IUI_FNV_OFFSET_BASIS, data, length);
}

/* iui_hash() of fixed names, precomputed so IDs built on them stay the same
 * without hashing the name every frame
 */
#define IUI_HASH_SLIDER 0x6eac67fcu             /* "slider" */
#define IUI_HASH_RANGE_SLIDER 0xa6c1a52eu       /* "range_slider" */
#define IUI_HASH_FULLSCREEN_SURFACE 0x3270223cu /* "fullscreen_surface" */

static inline uint32_t iui_hash_str(const char *str)
{
    return str ? iui_hash(str, strlen(str)) : iui_hash(NULL, 0);
}

/* Append the four bytes of @value, least significant first. */
static inline uint32_t iui_hash_u32(uint32_t hash, uint32_t value)
{
    for (int i = 0; i < 4; i++, value >>= 8)
        hash = (hash ^ (value & 0xffu)) * IUI_FNV_PRIME;
    return hash;
}

/* Quantize signed positions and hash the axes in order. */
static inline uint32_t iui_hash_pos(float x, float y)
{
    const float limit = 2000000.f;
    int32_t qx =
        (int32_t) (clamp_float(-limit, limit, isnan(x) ? 0.f : x) * 1000.f);
    int32_t qy =
        (int32_t) (clamp_float(-limit, limit, isnan(y) ? 0.f : y) * 1000.f);
    return iui_hash_u32(iui_hash_u32(IUI_FNV_OFFSET_BASIS, (uint32_t) qx),
                        (uint32_t) qy);
}

static inline uint32_t iui_id_seed(const iui_context *ctx)
{
    if (ctx->id_stack_index > 0)
        return ctx->id_stack[ctx->id_stack_index - 1];
    return IUI_FNV_OFFSET_BASIS;
}

static inline uint32_t iui_label_id(const iui_context *ctx, const char *label)
{
    uint32_t id =
        iui_hash_extend(iui_id_seed(ctx), label, label ? strlen(label) : 0);
    return id ? id : 1;
}

/* Base identity of a widget whose name key (iui_label_id()) is @key. Inside an
 * iui_push_id() scope it is the key itself, so it survives layout changes;
 * outside any scope the window and position are mixed in. iui_widget_register()
 * makes the ID unique within the frame.
 */
static inline uint32_t iui_widget_id_from_key(const iui_context *ctx,
                                              uint32_t key,
                                              iui_rect_t rect)
{
    if (ctx->id_stack_index > 0)
        return key;

    uint32_t window = ctx->current_window ? ctx->current_window->id : 0;
    uint32_t id =
        iui_hash_u32(iui_hash_u32(key, window), iui_hash_pos(rect.x, rect.y));
    return id ? id : 1;
}

/* Base identity of a widget the caller named with an explicit ID (@key is its
 * iui_label_id()): the position is left out everywhere, so it survives layout
 * changes outside an iui_push_id() scope as it does inside one.
 */
static inline uint32_t iui_widget_id_named(const iui_context *ctx, uint32_t key)
{
    if (ctx->id_stack_index > 0)
        return key;

    uint32_t id =
        iui_hash_u32(key, ctx->current_window ? ctx->current_window->id : 0);
    return id ? id : 1;
}

static inline uint32_t iui_widget_id(const iui_context *ctx,
                                     const char *label,
                                     iui_rect_t rect)
{
    return iui_widget_id_from_key(ctx, iui_label_id(ctx, label), rect);
}

/* Color blending - clamp t to [0,1] to prevent integer overflow */
static inline uint32_t lerp_color(uint32_t a, uint32_t b, float t)
{
    /* Clamp t to valid range to prevent overflow in integer math */
    if (!(t > 0.f)) /* also NaN */
        return a;
    if (t >= 1.f)
        return b;
    int tt = (int) (t * 256.f);
    int oneminust = 256 - tt;
    uint32_t A =
        (((a >> 24) & 0xFF) * oneminust + ((b >> 24) & 0xFF) * tt) >> 8;
    uint32_t B =
        (((a >> 16) & 0xFF) * oneminust + ((b >> 16) & 0xFF) * tt) >> 8;
    uint32_t G = (((a >> 8) & 0xFF) * oneminust + ((b >> 8) & 0xFF) * tt) >> 8;
    uint32_t R = (((a >> 0) & 0xFF) * oneminust + ((b >> 0) & 0xFF) * tt) >> 8;
    return (A << 24) | (B << 16) | (G << 8) | R;
}

/* MD3 state layer: overlay base_color with specified alpha (0x00-0xFF) */
static inline uint32_t iui_state_layer(uint32_t base_color, uint8_t alpha)
{
    return (base_color & 0x00FFFFFF) | ((uint32_t) alpha << 24);
}

/* @color at the MD3 disabled content opacity */
static inline uint32_t iui_dimmed(uint32_t color)
{
    return iui_state_layer(color, IUI_STATE_DISABLE_ALPHA);
}

/* @color, dimmed if @disabled */
static inline uint32_t iui_dim_if_disabled(uint32_t color, bool disabled)
{
    return disabled ? iui_dimmed(color) : color;
}

/* Fixed-point division by 255: (x * 257 + 128) >> 16 gives exact x/255 */
#define IUI_DIV255(x) (((x) * 257 + 128) >> 16)

/* Blend two colors: dst over src with alpha (Porter-Duff "over") */
static inline uint32_t iui_blend_color(uint32_t dst, uint32_t src)
{
    uint32_t sa = (src >> 24) & 0xFF;
    if (sa == 0)
        return dst;
    if (sa == 255)
        return src;

    uint32_t da = (dst >> 24) & 0xFF;
    uint32_t dr = (dst >> 16) & 0xFF;
    uint32_t dg = (dst >> 8) & 0xFF;
    uint32_t db = dst & 0xFF;

    uint32_t sr = (src >> 16) & 0xFF;
    uint32_t sg = (src >> 8) & 0xFF;
    uint32_t sb = src & 0xFF;

    uint32_t inv_sa = 255 - sa;
    uint32_t oa = sa + IUI_DIV255(da * inv_sa);
    if (oa == 0)
        return 0;

    uint32_t da_inv = IUI_DIV255(da * inv_sa);
    uint32_t or = (sr * sa + dr * da_inv) / oa;
    uint32_t og = (sg * sa + dg * da_inv) / oa;
    uint32_t ob = (sb * sa + db * da_inv) / oa;

    return (oa << 24) | (or << 16) | (og << 8) | ob;
}

/* UTF-8 Handling Utilities
 *
 * These functions provide proper multi-byte character handling for cursor
 * positioning, text selection, and word boundary detection.
 */

/* Check if byte is a UTF-8 continuation byte (10xxxxxx) */
static inline bool iui_utf8_is_continuation(unsigned char c)
{
    return (c & 0xC0) == 0x80;
}

/* Get the byte length of a UTF-8 code point from its leading byte.
 * Returns 1 for ASCII, 2-4 for multi-byte, 1 for invalid (treat as single).
 */
static inline size_t iui_utf8_codepoint_len(unsigned char c)
{
    if ((c & 0x80) == 0)
        return 1; /* ASCII: 0xxxxxxx */
    if ((c & 0xE0) == 0xC0)
        return 2; /* 2-byte: 110xxxxx */
    if ((c & 0xF0) == 0xE0)
        return 3; /* 3-byte: 1110xxxx */
    if ((c & 0xF8) == 0xF0)
        return 4; /* 4-byte: 11110xxx */
    return 1;     /* Invalid: treat as single byte */
}

/* Advance to the next UTF-8 code point boundary. Skips the byte at @pos and the
 * continuation bytes that follow it, at most as many as its lead byte claims,
 * so a truncated sequence ends at the next non-continuation byte, matching
 * iui_utf8_prev() and iui_utf8_clamp_pos().
 * Returns new byte position, clamped to len.
 */
static inline size_t iui_utf8_next(const char *buffer, size_t pos, size_t len)
{
    if (pos >= len)
        return len;
    size_t end = pos + iui_utf8_codepoint_len((unsigned char) buffer[pos]);
    for (pos++; pos < end && pos < len; pos++) {
        if (!iui_utf8_is_continuation((unsigned char) buffer[pos]))
            break;
    }
    return pos;
}

/* Start of the code point holding the byte at @pos, as iui_utf8_next() splits
 * the text: a continuation byte belongs to the lead byte up to three bytes
 * before it whose sequence covers it, and is a code point of its own (stray)
 * otherwise.
 */
static inline size_t iui_utf8_start(const char *buffer, size_t pos)
{
    size_t lead = pos;
    while (lead > 0 && pos - lead < 3 &&
           iui_utf8_is_continuation((unsigned char) buffer[lead]))
        lead--;
    unsigned char c = (unsigned char) buffer[lead];
    if (lead == pos || iui_utf8_is_continuation(c))
        return pos;
    return lead + iui_utf8_codepoint_len(c) > pos ? lead : pos;
}

/* Move to the previous UTF-8 code point boundary.
 * Returns new byte position, or 0 if at start.
 */
static inline size_t iui_utf8_prev(const char *buffer, size_t pos)
{
    return pos == 0 ? 0 : iui_utf8_start(buffer, pos - 1);
}

/* Decode a UTF-8 code point at position with bounds checking.
 * Returns Unicode code point, or U+FFFD for invalid/truncated sequences.
 */
static inline uint32_t iui_utf8_decode(const char *buffer,
                                       size_t pos,
                                       size_t len)
{
    if (pos >= len)
        return 0xFFFD;

    unsigned char first = (unsigned char) buffer[pos];
    if (first < 0x80)
        return first;
    size_t count = iui_utf8_codepoint_len(first);
    if (count == 1 || count > len - pos)
        return 0xFFFD;

    static const uint32_t minimum[] = {0, 0, 0x80, 0x800, 0x10000};
    uint32_t cp = first & (0x7Fu >> count);
    for (size_t i = 1; i < count; i++) {
        unsigned char byte = (unsigned char) buffer[pos + i];
        if (!iui_utf8_is_continuation(byte))
            return 0xFFFD;
        cp = (cp << 6) | (byte & 0x3F);
    }
    if (cp < minimum[count] || cp > 0x10FFFF || (cp >= 0xD800 && cp <= 0xDFFF))
        return 0xFFFD;
    return cp;
}

/* Check if a Unicode code point is a word character (letters, digits, _).
 * Handles basic Latin, extended Latin, and common Unicode letter ranges.
 */
static inline bool iui_utf8_is_word_char(uint32_t cp)
{
    /* ASCII word characters */
    if ((cp >= 'a' && cp <= 'z') || (cp >= 'A' && cp <= 'Z') ||
        (cp >= '0' && cp <= '9') || cp == '_')
        return true;
    /* Latin Extended-A/B (accented letters) */
    if (cp >= 0x00C0 && cp <= 0x024F)
        return true;
    /* Greek and Coptic */
    if (cp >= 0x0370 && cp <= 0x03FF)
        return true;
    /* Cyrillic */
    if (cp >= 0x0400 && cp <= 0x04FF)
        return true;
    /* CJK Unified Ideographs (Chinese, Japanese, Korean) */
    if (cp >= 0x4E00 && cp <= 0x9FFF)
        return true;
    /* Hiragana */
    if (cp >= 0x3040 && cp <= 0x309F)
        return true;
    /* Katakana */
    if (cp >= 0x30A0 && cp <= 0x30FF)
        return true;
    /* Hangul Syllables */
    if (cp >= 0xAC00 && cp <= 0xD7AF)
        return true;
    return false;
}

/* Start of the run of word characters ending at byte @pos of @buffer (@len
 * bytes long), or @pos if the code point before it is not a word character
 */
static inline size_t iui_utf8_word_start(const char *buffer,
                                         size_t len,
                                         size_t pos)
{
    while (pos > 0) {
        size_t prev = iui_utf8_prev(buffer, pos);
        if (!iui_utf8_is_word_char(iui_utf8_decode(buffer, prev, len)))
            break;
        pos = prev;
    }
    return pos;
}

/* End of the run of word characters starting at byte @pos */
static inline size_t iui_utf8_word_end(const char *buffer,
                                       size_t len,
                                       size_t pos)
{
    while (pos < len &&
           iui_utf8_is_word_char(iui_utf8_decode(buffer, pos, len)))
        pos = iui_utf8_next(buffer, pos, len);
    return pos;
}

/* Encode a Unicode code point to UTF-8.
 *
 * Returns bytes written (1-4). Buffer must have at least 4 bytes available.
 * Invalid code points (surrogates, >U+10FFFF) encode as U+FFFD.
 */
static inline size_t iui_utf8_encode(uint32_t cp, char *out)
{
    /* Reject surrogates (U+D800..U+DFFF) and values > U+10FFFF */
    if ((cp >= 0xD800 && cp <= 0xDFFF) || cp > 0x10FFFF)
        cp = 0xFFFD; /* Replacement character */
    if (cp < 0x80) {
        out[0] = (char) cp;
        return 1;
    }
    if (cp < 0x800) {
        out[0] = (char) (0xC0 | (cp >> 6));
        out[1] = (char) (0x80 | (cp & 0x3F));
        return 2;
    }
    if (cp < 0x10000) {
        out[0] = (char) (0xE0 | (cp >> 12));
        out[1] = (char) (0x80 | ((cp >> 6) & 0x3F));
        out[2] = (char) (0x80 | (cp & 0x3F));
        return 3;
    }
    out[0] = (char) (0xF0 | (cp >> 18));
    out[1] = (char) (0x80 | ((cp >> 12) & 0x3F));
    out[2] = (char) (0x80 | ((cp >> 6) & 0x3F));
    out[3] = (char) (0x80 | (cp & 0x3F));
    return 4;
}

/* Validate a caller-owned edit buffer without reading past its capacity. */
static inline bool iui_edit_buffer_valid(const char *buffer, size_t size)
{
    return buffer && size > 0 && memchr(buffer, '\0', size) != NULL;
}

/* Length of a caller-owned edit buffer, found without reading past its
 * capacity, or SIZE_MAX if it is not a valid buffer (iui_edit_buffer_valid).
 */
static inline size_t iui_edit_buffer_len(const char *buffer, size_t size)
{
    const char *nul = buffer && size > 0 ? memchr(buffer, '\0', size) : NULL;
    return nul ? (size_t) (nul - buffer) : SIZE_MAX;
}

/* Snap @pos, clamped to @len, back to a code point boundary */
static inline size_t iui_utf8_clamp_pos(const char *buffer,
                                        size_t pos,
                                        size_t len)
{
    return pos >= len ? len : iui_utf8_start(buffer, pos);
}

/* Text editing core (edit.c), shared by the text field and search widgets */

/* Order the selection so selection_start <= selection_end */
void iui_edit_normalize(iui_edit_state *state);

/* Snap the cursor, selection and click anchor to code point boundaries */
void iui_edit_clamp(const char *buffer, size_t len, iui_edit_state *state);

/* Apply this frame's typed character and editing key (arrows with Shift/Ctrl,
 * Home, End, Backspace, Delete) to @buffer, whose length *@len is updated.
 * @state must be clamped to the text (iui_edit_clamp). Typing replaces the
 * selection.
 *
 * Returns true if the text changed. Callers clear the consumed input.
 */
bool iui_edit_process(iui_context *ctx,
                      char *buffer,
                      size_t size,
                      size_t *len,
                      iui_edit_state *state);

/* iui_edit_process() for widgets that keep only a cursor (no selection).
 * Validates @buffer against @size first.
 */
bool iui_edit_process_cursor(iui_context *ctx,
                             char *buffer,
                             size_t size,
                             size_t *cursor);

/* Widths as drawn of the code points of @buffer (@len bytes) that start before
 * each of the byte positions @pos[0..@n-1] (@n below 32), measured in one walk.
 * @masked measures one '*' per code point, as password mode draws them.
 */
void iui_edit_widths_to(iui_context *ctx,
                        const char *buffer,
                        size_t len,
                        bool masked,
                        const size_t *pos,
                        float *width,
                        int n);

/* Width of the first @pos bytes of @buffer (@len bytes) as drawn */
static inline float iui_edit_width_to(iui_context *ctx,
                                      const char *buffer,
                                      size_t len,
                                      size_t pos,
                                      bool masked)
{
    float width;
    iui_edit_widths_to(ctx, buffer, len, masked, &pos, &width, 1);
    return width;
}

/* Text rendering helpers (implemented in draw.c) */
float iui_get_text_width(iui_context *ctx, const char *text);
float iui_get_codepoint_width(iui_context *ctx, uint32_t cp);

/* Draw @text with its top-left corner at (x, y). @width is its measured width,
 * which ink-bounds tracking needs; pass a negative value to have it measured
 * only when tracking is enabled.
 */
void iui_internal_draw_text_w(iui_context *ctx,
                              float x,
                              float y,
                              const char *text,
                              float width,
                              uint32_t color);

static inline void iui_internal_draw_text(iui_context *ctx,
                                          float x,
                                          float y,
                                          const char *text,
                                          uint32_t color)
{
    iui_internal_draw_text_w(ctx, x, y, text, -1.f, color);
}
void draw_align_text(iui_context *ctx,
                     const iui_rect_t *rect,
                     const char *text,
                     uint32_t srgb_color,
                     iui_text_alignment_t alignment);

/* Icon rendering helpers (implemented in icons.c) */
void iui_draw_textfield_icon(iui_context *ctx,
                             iui_textfield_icon_t icon,
                             float cx,
                             float cy,
                             float size,
                             uint32_t color);
void iui_draw_icon(iui_context *ctx,
                   float cx,
                   float cy,
                   float size,
                   const char *icon_name,
                   uint32_t color);

/* Vector font rendering (implemented in font.c) */
void iui_draw_text_vec(iui_context *ctx,
                       float x,
                       float y,
                       const char *text,
                       uint32_t color);
float iui_codepoint_width_vec(uint32_t cp, float font_height);

/* Draw @text in the built-in vector font through the path callbacks of @vector,
 * with no context: the glyph paths iui_draw_text_vec() emits, the same ones for
 * the same arguments. (@x, @y) is the top left of the text box, @font_height
 * the size and @ascent the built-in font's ascent (ctx->font_ascent). A
 * renderer extension that records text replays it through this.
 *
 * Returns false if @vector->path_overflowed reported dropped points after a
 * stroke. @vector needs all four path callbacks.
 */
bool iui_vector_text_emit(const iui_vector_t *vector,
                          void *user,
                          float x,
                          float y,
                          const char *text,
                          float font_height,
                          int ascent,
                          uint32_t color);

/* Width of @text in the built-in vector font at @font_height. Widgets measure
 * through iui_get_text_width(), which uses the renderer and the text cache.
 */
float iui_text_width_vec(const char *text, float font_height);

/* Stroke width of the built-in vector font at @font_height */
float iui_text_pen_width_vec(float font_height);

/* Rows the glyph bodies of the built-in vector font span, from the top of the
 * text box to the lowest point of any glyph, at @font_height
 */
float iui_text_height_vec(float font_height);

/* Typography, shape, and spacing token presets (defined in core.c) */
extern const iui_typography_scale iui_typography_scale_default;
extern const iui_typography_scale iui_typography_scale_dense;
extern const iui_shape_tokens iui_shape_tokens_default;
extern const iui_shape_tokens iui_shape_tokens_compact;

/* Corner radius of a widget: its built-in @radius moved by how far the
 * context's @token is from the default table, so the default tokens draw the
 * built-in shape and an override moves it. Never negative.
 */
static inline float iui_shape_corner(float radius, float token, float dflt)
{
    float r = radius + (token - dflt);
    return r > 0.f ? r : 0.f;
}
#define IUI_SHAPE_CORNER(ctx, radius, token)        \
    iui_shape_corner((radius), (ctx)->shapes.token, \
                     iui_shape_tokens_default.token)

/* @radius limited to half the shorter side of @rect, so a large token cannot
 * overshoot the widget
 */
static inline float iui_shape_fit(float radius, iui_rect_t rect)
{
    float half = (rect.width < rect.height ? rect.width : rect.height) * 0.5f;
    return radius < half ? radius : half;
}

/* Pill radius for a @height tall widget: half of it, or the context's full
 * token when that is set and smaller
 */
static inline float iui_shape_pill(const iui_context *ctx, float height)
{
    float half = height * 0.5f, full = ctx->shapes.full;
    return full > 0.f && full < half ? full : half;
}

/* Draw internal functions (draw.c) */

/* Draw a rectangle outline */
void iui_draw_rect_outline(iui_context *ctx,
                           iui_rect_t rect,
                           float width,
                           uint32_t color);

/* Outline @rect with rounded corners of radius @corner and stroke @width. Uses
 * arcs when the renderer has them; otherwise insets a @fill-colored shape over
 * an outline-colored one, or falls back to square edges when there is no fill
 * (0). The fill itself is not drawn when arcs are available.
 */
void iui_draw_round_outline(iui_context *ctx,
                            iui_rect_t rect,
                            float corner,
                            float width,
                            uint32_t color,
                            uint32_t fill);

/* Push @rect as the clip without intersecting it with the current one, for
 * decorations that may extend past their container (slider value bubble). Pair
 * with iui_pop_clip(); returns false if the clip stack is full.
 */
bool iui_push_clip_unbounded(iui_context *ctx, iui_rect_t rect);

/* Clip the content of a surface at the screen edge (drawer, side or bottom
 * sheet) to @rect, as iui_push_clip() does but not intersected with the current
 * clip: such a surface lies above the window it may be begun in, so that
 * window's clip does not bound it. Pair with iui_pop_clip(); returns false if
 * the clip stack is full.
 */
bool iui_push_edge_clip(iui_context *ctx, iui_rect_t rect);

/* Clip to the whole screen, not intersected with the current clip, for the
 * scrim, shadow and surface of a surface at the screen edge begun inside a
 * window. Pair with iui_pop_clip(); returns false if the clip stack is full.
 */
bool iui_push_screen_clip(iui_context *ctx);

/* Apply the top of the clip stack (or no clip when empty) to the renderer and
 * the ink bounds
 */
void iui_apply_clip(iui_context *ctx);

/* Draw focus ring around a rect (called internally by widgets)
 *
 * Uses primary color with 3dp width and 2dp offset per MD3 spec
 */
void iui_draw_focus_ring(iui_context *ctx,
                         iui_rect_t bounds,
                         float corner_radius);

/* Draw the high-contrast inner outline of the focus ring, if the theme sets
 * focus_ring. Call it after the widget's own fill, which it lies over.
 */
void iui_draw_focus_inner(iui_context *ctx,
                          iui_rect_t bounds,
                          float corner_radius);

/* Internal drawing helpers with software fallback */
void iui_draw_line_soft(iui_context *ctx,
                        float x0,
                        float y0,
                        float x1,
                        float y1,
                        float width,
                        uint32_t color);
void iui_draw_circle_soft(iui_context *ctx,
                          float cx,
                          float cy,
                          float radius,
                          uint32_t fill_color,
                          uint32_t stroke_color,
                          float stroke_width);
void iui_draw_arc_soft(iui_context *ctx,
                       float cx,
                       float cy,
                       float radius,
                       float start_angle,
                       float end_angle,
                       float width,
                       uint32_t color);

/* Position in [0, 1) within the current cycle of @period seconds of the
 * indeterminate progress clock
 */
float iui_progress_phase(const iui_context *ctx, float period);

/* Toolbar, driven by the navigation dispatch (toolbar.c) */
void iui_toolbar_begin(iui_context *ctx,
                       iui_toolbar_state *state,
                       float x,
                       float y,
                       float width,
                       int total_items);
bool iui_toolbar_action(iui_context *ctx,
                        iui_toolbar_state *state,
                        const char *icon,
                        const char *label);
bool iui_toolbar_overflow(iui_context *ctx, iui_toolbar_state *state);
void iui_toolbar_end(iui_context *ctx, iui_toolbar_state *state);

/* Event system functions (event.c) */

/* Frame end: clear the input edges the frame consumed */
void iui_input_frame_end(iui_context *ctx);

/* Input layer system functions (core.c) */

/* Frame start: swap double buffers and reset registration counter */
void iui_input_layer_frame_begin(iui_context *ctx);

/* The one place every limit and rule violation is reported. The first report of
 * a frame is kept; iui_begin_frame() clears it.
 */
void iui_status_report(iui_context *ctx,
                       iui_status status,
                       iui_status_detail_t detail);

/* Push the surface layer whose stable ID lives in @layer_id. A zero ID is
 * replaced by a fresh one, which the caller keeps for later frames.
 * Returns false (and pushes nothing) when IUI_MAX_INPUT_LAYERS is reached.
 */
bool iui_push_layer(iui_context *ctx, int *layer_id);

/* Remove the layer @layer_id wherever it sits in the stack. Surfaces remove
 * their own ID rather than popping the top, so a layer pushed above them and
 * left behind cannot make them remove the wrong entry. No-op if absent.
 */
void iui_remove_layer(iui_context *ctx, int layer_id);

/* Register @bounds as covered by the surface drawing now. While a modal owner
 * is drawing, a left press or release inside it counts as inside that modal, so
 * empty modal background does not dismiss it; the region is stored only for a
 * layer pushed inside that modal (modals block through the owner stack). A
 * @window region, the frame of the window being begun (pushed as a layer),
 * blocks only windows drawn before it.
 *
 * Returns false if IUI_MAX_BLOCKING_REGIONS is reached.
 */
bool iui_register_region(iui_context *ctx, iui_rect_t bounds, bool window);

/* iui_register_region() for a surface other than a window */
static inline bool iui_register_blocking_region(iui_context *ctx,
                                                iui_rect_t bounds)
{
    return iui_register_region(ctx, bounds, false);
}

/* True if a surface drawn last frame above the content drawing now (a standard
 * sheet, drawer or later window) covers @pos.
 */
bool iui_layer_blocks_point(const iui_context *ctx, iui_vec2 pos);

/* The part of @rect the renderer shows under the current clip (zero size if it
 * is clipped away). Widgets hit-test this part only (iui_pointer_in(),
 * iui_get_component_state()), so what is cut off cannot be clicked.
 */
static inline iui_rect_t iui_clip_visible(const iui_context *ctx,
                                          iui_rect_t rect)
{
    if (ctx->clip.depth == 0)
        return rect;
    iui_rect_t c = ctx->clip.stack[ctx->clip.depth - 1];
    float x0 = fmaxf(rect.x, c.x), y0 = fmaxf(rect.y, c.y);
    float x1 = fminf(rect.x + rect.width, c.x + c.width);
    float y1 = fminf(rect.y + rect.height, c.y + c.height);
    return (iui_rect_t) {x0, y0, fmaxf(0.f, x1 - x0), fmaxf(0.f, y1 - y0)};
}

/* @pos is on @visible, the part of a widget the clip shows, and no surface
 * above it takes the input. The caller has checked that no modal blocks it.
 */
static inline bool iui_visible_reaches(const iui_context *ctx,
                                       const iui_rect_t *visible,
                                       iui_vec2 pos)
{
    return in_rect(visible, pos) && !iui_layer_blocks_point(ctx, pos);
}

/* Where this frame's pointer input acts: on a frame with a left press, the
 * position it was pressed at (the pointer may have moved on before the frame
 * ran), else the pointer.
 */
static inline iui_vec2 iui_hit_pos(const iui_context *ctx)
{
    return (ctx->mouse_pressed & IUI_MOUSE_LEFT) ? ctx->left_press_pos
                                                 : ctx->mouse_pos;
}

/* Pointer input this frame (a press at its own position) is over the part of
 * @rect the clip shows and no modal or surface above it takes the input. What
 * the clip hides takes no input, so a widget scrolled out of its region cannot
 * be clicked.
 */
static inline bool iui_pointer_in(const iui_context *ctx, iui_rect_t rect)
{
    if (iui_modal_blocks_input(ctx))
        return false;
    iui_rect_t visible = iui_clip_visible(ctx, rect);
    return iui_visible_reaches(ctx, &visible, iui_hit_pos(ctx));
}

/* Wheel input this frame lands on the part of @rect the clip shows, with no
 * modal or surface above it. The wheel acts where the pointer is now, not at a
 * press delivered in the same frame.
 */
static inline bool iui_wheel_in(const iui_context *ctx, iui_rect_t rect)
{
    if ((ctx->scroll_wheel_dx == 0.f && ctx->scroll_wheel_dy == 0.f) ||
        iui_modal_blocks_input(ctx))
        return false;
    iui_rect_t visible = iui_clip_visible(ctx, rect);
    return iui_visible_reaches(ctx, &visible, ctx->mouse_pos);
}

/* Modal owner stack (modal.c) */

/* Content of the owner drawing now (the top one) lies under the press
 * (@press_in) or the release (@release_in) of the left click released this
 * frame: note it as inside that owner, for ov_modal_dismissed().
 */
static inline void iui_modal_note_inside(iui_context *ctx,
                                         bool press_in,
                                         bool release_in)
{
    iui_modal_entry *e = &ctx->modal.stack[ctx->modal.rendering - 1];
    if (!(ctx->mouse_released & IUI_MOUSE_LEFT))
        return;
    e->pressed_inside |= press_in;
    e->released_inside |= release_in;
}

/* Overlay kinds behind iui_overlay_*() (modal.c dispatches to them). Each lives
 * in the module that owns the widget; a kind whose module is disabled has no
 * definition, and the dispatcher leaves it out by the CONFIG_MODULE_* symbol.
 */
void ov_modal_close(iui_context *ctx);
bool ov_modal_begin(iui_context *ctx, const char *id);
void ov_modal_end(iui_context *ctx);
bool ov_modal_active(const iui_context *ctx);
bool ov_modal_dismissed(const iui_context *ctx);

void ov_menu_open(iui_menu_state *menu, float x, float y);
void ov_menu_close(iui_menu_state *menu);
bool ov_menu_begin(iui_context *ctx,
                   iui_menu_state *menu,
                   const iui_menu_options *options);
bool ov_menu_item(iui_context *ctx,
                  iui_menu_state *menu,
                  const iui_overlay_item_t *item);
void ov_menu_end(iui_context *ctx, iui_menu_state *menu);

void ov_dialog_open(iui_dialog_state *dialog,
                    const char *title,
                    const char *message,
                    const char *buttons);
void ov_dialog_close(iui_dialog_state *dialog);
int ov_dialog_begin(iui_context *ctx,
                    iui_dialog_state *dialog,
                    float screen_width,
                    float screen_height);

void ov_fullscreen_open(iui_fullscreen_dialog_state *dialog, const char *title);
void ov_fullscreen_close(iui_fullscreen_dialog_state *dialog);
bool ov_fullscreen_begin(iui_context *ctx,
                         iui_fullscreen_dialog_state *dialog,
                         float screen_width,
                         float screen_height);
bool ov_fullscreen_item(iui_context *ctx,
                        iui_fullscreen_dialog_state *dialog,
                        const char *label);
void ov_fullscreen_end(iui_context *ctx, iui_fullscreen_dialog_state *dialog);

void ov_search_open(iui_search_view_state *search);
void ov_search_close(iui_search_view_state *search);
bool ov_search_begin(iui_context *ctx,
                     iui_search_view_state *search,
                     float screen_width,
                     float screen_height,
                     const char *placeholder);
bool ov_search_item(iui_context *ctx,
                    iui_search_view_state *search,
                    const char *icon,
                    const char *text);
void ov_search_end(iui_context *ctx, iui_search_view_state *search);

void ov_snackbar_open(iui_snackbar_state *snackbar,
                      const char *message,
                      float duration,
                      const char *action_label);
void ov_snackbar_close(iui_snackbar_state *snackbar);
bool ov_snackbar_begin(iui_context *ctx,
                       iui_snackbar_state *snackbar,
                       float screen_width,
                       float screen_height);

void ov_bottom_sheet_open(iui_bottom_sheet_state *state);
void ov_bottom_sheet_close(iui_bottom_sheet_state *state);
bool ov_bottom_sheet_begin(iui_context *ctx,
                           iui_bottom_sheet_state *state,
                           float screen_width,
                           float screen_height);
void ov_bottom_sheet_end(iui_context *ctx, iui_bottom_sheet_state *state);

void ov_side_sheet_open(iui_side_sheet_state *state);
void ov_side_sheet_close(iui_side_sheet_state *state);
bool ov_side_sheet_begin(iui_context *ctx,
                         iui_side_sheet_state *state,
                         float screen_width,
                         float screen_height);
void ov_side_sheet_end(iui_context *ctx, iui_side_sheet_state *state);

void ov_nav_drawer_open(iui_nav_drawer_state *state);
void ov_nav_drawer_close(iui_nav_drawer_state *state);

void ov_date_picker_open(iui_date_picker_state *picker,
                         int year,
                         int month,
                         int day);
void ov_date_picker_close(iui_date_picker_state *picker);
bool ov_date_picker_begin(iui_context *ctx,
                          iui_date_picker_state *picker,
                          float screen_width,
                          float screen_height);

void ov_time_picker_open(iui_time_picker_state *picker,
                         int hour,
                         int minute,
                         bool use_24h);
void ov_time_picker_close(iui_time_picker_state *picker);
bool ov_time_picker_begin(iui_context *ctx,
                          iui_time_picker_state *picker,
                          float screen_width,
                          float screen_height);

/* Button forms behind iui_button() (core.c dispatches to them): text in
 * basic.c, the others in fab.c
 */
bool btn_text(iui_context *ctx,
              const char *label,
              iui_text_alignment_t alignment,
              iui_button_style_t style);
bool btn_fab(iui_context *ctx,
             float x,
             float y,
             const char *icon,
             iui_fab_size_t size);
bool btn_fab_extended(iui_context *ctx,
                      float x,
                      float y,
                      const char *icon,
                      const char *label);
bool btn_icon(iui_context *ctx,
              const char *icon,
              iui_icon_button_style_t style,
              bool *selected);
bool btn_fab_menu(iui_context *ctx, const iui_button_options *options);

/* Frame hooks: age owners at frame start; at frame end release every owner that
 * did not begin this frame (its widget stopped being drawn).
 */
void iui_modal_frame_begin(iui_context *ctx);
void iui_modal_frame_end(iui_context *ctx);

/* Focus system functions (core.c) */

/* Identify a labeled focusable widget drawn at @rect and register it for
 * keyboard focus. Equal base IDs within one frame (a label repeated in the same
 * iui_push_id() scope) get distinct IDs in draw order.
 *
 * Returns the ID.
 */
uint32_t iui_widget_register(iui_context *ctx,
                             const char *label,
                             iui_rect_t rect);

/* The same for a widget whose name key (iui_label_id()) is @key already. With
 * @by_name its base ID leaves the position out (iui_widget_id_named()), for a
 * widget the caller named; the same key twice in a frame still gets distinct
 * IDs in draw order.
 */
uint32_t iui_widget_register_key(iui_context *ctx,
                                 uint32_t key,
                                 iui_rect_t rect,
                                 bool by_name);

/* The ID iui_widget_register() would give, without registering the widget for
 * focus: a widget that is not shown still takes its place among equal labels,
 * so the others keep their IDs. The label's key goes to @key_out if not NULL.
 */
uint32_t iui_widget_claim(iui_context *ctx,
                          const char *label,
                          iui_rect_t rect,
                          uint32_t *key_out);
void iui_process_focus_navigation(iui_context *ctx);
bool iui_widget_is_focused(const iui_context *ctx, uint32_t id);

/* Give keyboard focus to the widget of ID @id drawn this frame, as a click on
 * it does for a text field (nothing if it was not drawn)
 */
void iui_widget_focus(iui_context *ctx, uint32_t id);

/* True, and the key is consumed, if this frame's key activates the focused
 * widget: Enter, or Space (which a port delivers as the character U+0020)
 */
static inline bool iui_activation_key(iui_context *ctx)
{
    if (ctx->key_pressed == IUI_KEY_ENTER) {
        ctx->key_pressed = IUI_KEY_NONE;
        return true;
    }
    if (ctx->char_input == ' ') {
        ctx->char_input = 0;
        return true;
    }
    return false;
}

#ifdef CONFIG_FEATURE_DAMAGE
/* Damage table (damage.c): a table of @cap rectangles, @*count in use, takes
 * @r, which must be a non-empty rectangle of whole pixels. A rectangle already
 * covered is dropped, one that adds no more area than @r is merged, and when
 * the table is full @r joins the rectangle it grows least. The stored
 * rectangles always cover every rectangle added.
 */
void iui_damage_insert(iui_rect_t *tab,
                       size_t *count,
                       size_t cap,
                       iui_rect_t r);

/* Start a context's table with the whole screen damaged */
void iui_damage_init(iui_context *ctx, float screen_w, float screen_h);
#endif

/* Ink-bounds tracking - internal functions (draw.c)
 *
 * Tracks the union bounding box of all draw calls within a frame.
 *
 * Note: iui_ink_bounds_enable/get are public in iui.h
 */
void iui_ink_bounds_reset(iui_context *ctx);

/* Limit the ink bounds of later draw calls to @clip */
static inline void iui_ink_bounds_clip(iui_context *ctx, iui_clip_rect clip)
{
    ctx->ink_bounds.clip_x0 = clip.minx;
    ctx->ink_bounds.clip_y0 = clip.miny;
    ctx->ink_bounds.clip_x1 = clip.maxx;
    ctx->ink_bounds.clip_y1 = clip.maxy;
}

/* Logical pixels a primitive may write beyond the rectangle the library gives
 * for it: the rounding of the renderer, a stroke raised to one pixel, edge
 * coverage and a HiDPI scale of up to 3. A primitive is culled only when even
 * this much more of it lies outside the clip.
 */
#define IUI_CULL_MARGIN 4.f

/* True when a primitive covering [x0, x1) by [y0, y1) writes nothing because it
 * lies wholly outside the pixel clip the renderer has (ink_bounds.clip_*), so
 * its callback is skipped, or the clip has no area. A rectangle with a NaN, or
 * with x1 < x0 or y1 < y0, is not judged (unless the clip is empty): the
 * renderer decides.
 */
static inline bool iui_clip_misses(const iui_context *ctx,
                                   float x0,
                                   float y0,
                                   float x1,
                                   float y1)
{
#ifdef IUI_TEST_HOOKS
    if (ctx->no_clip_cull)
        return false;
#endif
    const iui_ink_bounds_t *c = &ctx->ink_bounds;
    if (c->clip_x1 <= c->clip_x0 || c->clip_y1 <= c->clip_y0)
        return true;
    return x0 <= x1 && y0 <= y1 &&
           (x0 - IUI_CULL_MARGIN >= c->clip_x1 ||
            x1 + IUI_CULL_MARGIN <= c->clip_x0 ||
            y0 - IUI_CULL_MARGIN >= c->clip_y1 ||
            y1 + IUI_CULL_MARGIN <= c->clip_y0);
}

/* Count a primitive and grow the ink bounds by the part of it inside the clip
 * (draw.c).
 *
 * Returns false when it is wholly outside the clip, so the caller skips the
 * renderer callback: a box or stroke past the clip writes no pixel.
 */
bool iui_ink_bounds_extend(iui_context *ctx,
                           float x,
                           float y,
                           float w,
                           float h);

static inline void iui_emit_box(iui_context *ctx,
                                iui_rect_t rect,
                                float radius,
                                uint32_t color)
{
    if (iui_ink_bounds_extend(ctx, rect.x, rect.y, rect.width, rect.height))
        ctx->renderer.draw_box(rect, radius, color, ctx->renderer.user);
}

/* Text formatter (format.inc, built into core.c): snprintf semantics (returns
 * the length the whole output has, always terminates when size > 0) over
 * integers, strings, characters and fixed-point decimals, with no printf and no
 * double arithmetic. iui_format_float() formats one float for a "%.Nf" style
 * format without promoting it to double.
 */
size_t iui_vformat(char *buf, size_t size, const char *fmt, va_list ap);
size_t iui_format(char *buf, size_t size, const char *fmt, ...);
size_t iui_format_float(char *buf, size_t size, const char *fmt, float value);

/* Whether text is measured and drawn by the renderer's raster callbacks (true)
 * or by the built-in vector font. Raster callbacks win when present unless
 * IUI_RENDERER_CAP_VECTOR_TEXT selects the vector font.
 */
static inline bool iui_text_is_raster(const iui_context *ctx)
{
    return ctx->renderer.text_width &&
           !((ctx->renderer_caps & IUI_RENDERER_CAP_VECTOR_TEXT) &&
             ctx->vector);
}

/* Height of one line of text: the rows from the top of the text box to the
 * lowest point of a glyph. That is font_height for raster text and for the
 * vector font at its default scale; the vector font at another scale is
 * iui_text_height_vec() tall, as the recorder of ports/port-cmd.h and the clip
 * test of iui_draw_text_w() take it.
 */
float iui_text_line_height(const iui_context *ctx);

/* Text width cache (draw.c). Off by default; not part of the public API, and
 * not linkable: the hooks are inline, so libiui.a exports no cache symbol. Call
 * iui_text_cache_clear() after changing the renderer font; it also resets the
 * hit and miss counts. With IUI_TEXT_CACHE_SIZE of 0 they do nothing.
 */
#if IUI_TEXT_CACHE_SIZE > 0
static inline void iui_text_cache_enable(iui_context *ctx, bool enable)
{
    if (ctx)
        ctx->text_cache.enabled = enable;
}

static inline void iui_text_cache_clear(iui_context *ctx)
{
    if (!ctx)
        return;
    bool enabled = ctx->text_cache.enabled;
    memset(&ctx->text_cache, 0, sizeof(ctx->text_cache));
    ctx->text_cache.enabled = enabled;
}

static inline void iui_text_cache_stats(const iui_context *ctx,
                                        int *hits,
                                        int *misses)
{
    if (!ctx)
        return;
    if (hits)
        *hits = ctx->text_cache.hits;
    if (misses)
        *misses = ctx->text_cache.misses;
}

static inline void iui_text_cache_frame_end(iui_context *ctx)
{
    if (!ctx)
        return;
    ctx->text_cache.frame++;
    ctx->text_cache.full = false;
}
#else
static inline void iui_text_cache_enable(iui_context *ctx, bool enable)
{
    (void) ctx, (void) enable;
}

static inline void iui_text_cache_clear(iui_context *ctx)
{
    (void) ctx;
}

static inline void iui_text_cache_stats(const iui_context *ctx,
                                        int *hits,
                                        int *misses)
{
    (void) ctx;
    if (hits)
        *hits = 0;
    if (misses)
        *misses = 0;
}

static inline void iui_text_cache_frame_end(iui_context *ctx)
{
    (void) ctx;
}
#endif /* IUI_TEXT_CACHE_SIZE > 0 */

/* Per-frame field tracking functions (core.c) */

/* Snapshot the focused field and active slider for a new frame */
void iui_field_tracking_frame_begin(iui_context *ctx);

/* Report a text field drawn this frame */
void iui_register_textfield(iui_context *ctx, const void *buffer);

/* Report a slider (masked ID) drawn this frame */
void iui_register_slider(iui_context *ctx, uint32_t slider_id);

/* Clear focus or drag state whose widget was not drawn this frame */
void iui_field_tracking_frame_end(iui_context *ctx);

/* MD3 Runtime Validation (Debug Builds)
 *
 * These macros validate that rendered components conform to MD3 specifications.
 * Active only when IUI_MD3_RUNTIME_VALIDATION is defined (debug builds).
 * Violations are reported via callback or stderr and tracked for testing.
 */

#ifdef IUI_MD3_RUNTIME_VALIDATION

/* Begin frame validation of @ctx - resets its tracking. iui_begin_frame() calls
 * it.
 */
static inline void iui_md3_frame_begin(iui_context *ctx)
{
    ctx->md3.count = 0;
    ctx->md3.total_violations = 0;
}

/* Track a component @ctx rendered and validate against MD3 spec */
static inline void iui_md3_track(iui_context *ctx,
                                 iui_md3_comp_type_t type,
                                 iui_rect_t bounds,
                                 float corner)
{
    md3_violation_t v = MD3_OK;
    const float scale = 1.f; /* layout uses one pixel per dp */
    int h = md3_round_px(bounds.height);
    int w = md3_round_px(bounds.width);

    /* Validate based on component type */
    switch (type) {
    case IUI_MD3_COMP_BUTTON:
        v |= md3_check_button(h, scale);
        v |= md3_check_touch_target(w, h, scale);
        break;
    case IUI_MD3_COMP_FAB:
        v |= md3_check_fab(h, scale);
        v |= md3_check_touch_target(w, h, scale);
        break;
    case IUI_MD3_COMP_FAB_SMALL:
        /* Visually below 48dp; the hit area is expanded separately */
        v |= md3_check_fab_small(h, scale);
        break;
    case IUI_MD3_COMP_FAB_LARGE:
        v |= md3_check_fab_large(h, scale);
        break;
    case IUI_MD3_COMP_CHIP:
        v |= md3_check_chip(h, scale);
        v |= md3_check_touch_target(w, h, scale);
        break;
    case IUI_MD3_COMP_TEXTFIELD:
        v |= md3_check_textfield(h, scale);
        break;
    case IUI_MD3_COMP_SWITCH:
    case IUI_MD3_COMP_SLIDER:
    case IUI_MD3_COMP_TAB:
    case IUI_MD3_COMP_SEGMENTED:
        v |= md3_check_touch_target(w, h, scale);
        break;
    case IUI_MD3_COMP_CHECKBOX:
        v |= md3_check_checkbox_touch(w, h, scale);
        break;
    case IUI_MD3_COMP_RADIO:
        v |= md3_check_radio_touch(w, h, scale);
        break;
    case IUI_MD3_COMP_SEARCH_BAR:
        v |= md3_check_search_bar(h, scale);
        v |= md3_check_touch_target(w, h, scale);
        break;
    case IUI_MD3_COMP_SIDE_SHEET:
        v |= md3_check_side_sheet_width(w, scale);
        break;
    case IUI_MD3_COMP_CAROUSEL:
        v |= md3_check_carousel_item_width(w, scale);
        v |= md3_check_carousel_corner(md3_round_px(corner), scale);
        break;
    case IUI_MD3_COMP_NAV_RAIL:
        /* Accept both collapsed and expanded rail widths */
        if (md3_check_nav_rail_width(w, scale) != MD3_OK &&
            md3_check_nav_rail_expanded_width(w, scale) != MD3_OK) {
            v |= MD3_SIZE_MISMATCH;
        }
        break;
    case IUI_MD3_COMP_NAV_RAIL_INDICATOR:
        v |= md3_check_nav_rail_indicator(h, scale);

        /* In expanded mode, indicator width varies, so only check height and
         * corner
         */
        v |= md3_check_nav_rail_corner(md3_round_px(corner), scale);
        break;
    case IUI_MD3_COMP_NAV_DRAWER:
        v |= md3_check_nav_drawer_width(w, scale);
        break;
    case IUI_MD3_COMP_NAV_BAR:
        v |= md3_check_nav_bar(h, scale);
        break;
    case IUI_MD3_COMP_BOTTOM_APP_BAR:
        v |= md3_check_bottom_app_bar(h, scale);
        break;
    case IUI_MD3_COMP_MENU:
        v |= md3_check_menu_width(w, scale);
        v |= md3_check_menu_corner(md3_round_px(corner), scale);
        break;
    case IUI_MD3_COMP_LIST_ITEM_ONE_LINE:
        v |= md3_check_list_item_one_line(h, scale);
        break;
    case IUI_MD3_COMP_LIST_ITEM_TWO_LINE:
        v |= md3_check_list_item_two_line(h, scale);
        break;
    case IUI_MD3_COMP_LIST_ITEM_THREE_LINE:
        v |= md3_check_list_item_three_line(h, scale);
        break;
    case IUI_MD3_COMP_SNACKBAR:
        v |= md3_check_snackbar(h, scale);
        v |= md3_check_snackbar_corner(md3_round_px(corner), scale);
        break;
    case IUI_MD3_COMP_CARD:
        v |= md3_check_card_corner(md3_round_px(corner), scale);
        break;
    case IUI_MD3_COMP_DIALOG:
        v |= md3_check_dialog_width(w, scale);
        v |= md3_check_dialog_corner(md3_round_px(corner), scale);
        break;
    case IUI_MD3_COMP_BOTTOM_SHEET:
        v |= md3_check_bottom_sheet_corner(md3_round_px(corner), scale);
        v |= md3_check_bottom_sheet_min_height(h, scale);
        break;
    case IUI_MD3_COMP_TOOLTIP:
        v |= md3_check_tooltip_width(w, scale);
        v |= md3_check_tooltip_corner(md3_round_px(corner), scale);
        break;
    case IUI_MD3_COMP_BANNER:
        v |= md3_check_banner(h, scale);
        break;
    case IUI_MD3_COMP_TOOLBAR_DOCKED:
        v |= md3_check_toolbar_docked(h, scale);
        break;
    case IUI_MD3_COMP_TOOLBAR_FLOATING:
        v |= md3_check_toolbar_floating(h, scale);
        v |= md3_check_toolbar_floating_corner(md3_round_px(corner), scale);
        break;
    case IUI_MD3_COMP_BUTTON_GROUP:
        v |= md3_check_button_group(h, scale);
        break;
    case IUI_MD3_COMP_SPLIT_BUTTON:
        v |= md3_check_split_button(h, scale);
        break;
    case IUI_MD3_COMP_FAB_MENU_ITEM:
        v |= md3_check_fab_menu_item(h, scale);
        break;
    case IUI_MD3_COMP_SLIDER_TICK:
        v |= md3_check_slider_tick(h, scale);
        v |= md3_check_slider_tick(w, scale);
        break;
    case IUI_MD3_COMP_LOADING_INDICATOR:
        v |= md3_check_loading_indicator(h, scale);
        v |= md3_check_loading_indicator(w, scale);
        break;
    default:
        break;
    }

    if (v != MD3_OK)
        ctx->md3.total_violations++;

    /* Past IUI_MD3_MAX_TRACKED a component is still checked, but not kept */
    if (ctx->md3.count >= IUI_MD3_MAX_TRACKED)
        return;
    iui_md3_tracked_t *t = &ctx->md3.components[ctx->md3.count++];
    t->type = type;
    t->bounds = bounds;
    t->corner_radius = corner;
    t->violations = v;
}

/* Get validation results for the current frame of @ctx */
static inline int iui_md3_get_violations(const iui_context *ctx)
{
    return ctx->md3.total_violations;
}

/* Get tracked component count */
static inline int iui_md3_get_tracked_count(const iui_context *ctx)
{
    return ctx->md3.count;
}

/* Get tracked component by index */
static inline const iui_md3_tracked_t *iui_md3_get_tracked(
    const iui_context *ctx,
    int index)
{
    if (index < 0 || index >= ctx->md3.count)
        return NULL;
    return &ctx->md3.components[index];
}

#else /* !IUI_MD3_RUNTIME_VALIDATION */

/* No-op stubs when validation disabled */
#define iui_md3_frame_begin(ctx) ((void) (ctx))
#define iui_md3_track(ctx, type, bounds, corner) \
    do {                                         \
        (void) (ctx);                            \
        (void) (bounds);                         \
        (void) (corner);                         \
    } while (0)
#define iui_md3_get_violations(ctx) (0)
#define iui_md3_get_tracked_count(ctx) (0)
#define iui_md3_get_tracked(ctx, index) ((void *) 0)

#endif /* IUI_MD3_RUNTIME_VALIDATION */

/* BEGIN shared widget helpers
 *
 * Small building blocks reused by the widget modules (basic, container, dialog,
 * menu, navigation, pickers, searchbar, ...). They are static inline because
 * the modules are compiled independently by Kconfig, so a helper cannot live in
 * any single optional source file.
 */

/* Overlay open/close animation speed (progress units per second) */
#define IUI_OVERLAY_ANIM_SPEED 8.f

/* Draw a hover/press state layer over @bounds. Nothing is drawn for the
 * disabled state: MD3 conveys "disabled" by dimming content, not by an overlay.
 */
static inline void iui_draw_hover_layer(iui_context *ctx,
                                        iui_rect_t bounds,
                                        float corner,
                                        uint32_t color,
                                        iui_state_t state)
{
    if (iui_state_is_interactive(state))
        iui_emit_box(ctx, bounds, corner,
                     iui_state_layer(color, iui_state_get_alpha(state)));
}

/* Draw @text centered horizontally and vertically inside @rect */
static inline void iui_draw_text_centered_w(iui_context *ctx,
                                            iui_rect_t rect,
                                            const char *text,
                                            float text_w,
                                            uint32_t color)
{
    iui_internal_draw_text_w(
        ctx, rect.x + (rect.width - text_w) * 0.5f,
        rect.y + (rect.height - iui_text_line_height(ctx)) * 0.5f, text, text_w,
        color);
}

/* iui_draw_text_centered_w() measuring @text itself */
static inline void iui_draw_text_centered(iui_context *ctx,
                                          iui_rect_t rect,
                                          const char *text,
                                          uint32_t color)
{
    iui_draw_text_centered_w(ctx, rect, text, iui_get_text_width(ctx, text),
                             color);
}

/* Step an overlay open/close animation toward 1 (open) or 0 (closed) */
static inline void iui_anim_step(float *progress, bool open, float dt)
{
    float target = open ? 1.f : 0.f, step = dt * IUI_OVERLAY_ANIM_SPEED;
    if (*progress < target)
        *progress = fminf(target, *progress + step);
    else if (*progress > target)
        *progress = fmaxf(target, *progress - step);
}

/* Consume the current left click, including its eventual release. */
void iui_consume_left_click(iui_context *ctx);

/* Built-in overlays use their state address as the modal owner.
 *
 * Begin pushes @owner above any open owner, or, if it is already open,
 * re-enables its content for this frame without disturbing owners above it.
 * Returns false only if the modal stack is full.
 */
bool iui_overlay_modal_begin(iui_context *ctx, const void *owner);

/* Like begin, but only if @owner is already open; returns whether it is. */
bool iui_overlay_modal_resume(iui_context *ctx, const void *owner);

/* Begin @owner if @open, otherwise release it at once (an overlay closed since
 * the last frame must stop blocking the widgets drawn after it).
 *
 * Returns whether @owner's content is being drawn: false when closed, or when
 * the modal stack is full, in which case the overlay must skip its content and
 * its end call.
 */
bool iui_overlay_modal_enter(iui_context *ctx, const void *owner, bool open);

/* Stop drawing @owner's content (no-op unless @owner is the one drawing), or,
 * if it closed during this frame (!@open), release it.
 */
void iui_overlay_modal_end(iui_context *ctx, const void *owner, bool open);

/* A new left press landed outside the part of @rect the current clip shows and
 * outside @also, taken as is (pass an empty rect if there is no second area),
 * while @owner is the top owner, and came after it opened: the press is
 * consumed and the caller closes the overlay. Clicks outside an overlay below
 * the top one belong to the overlay above it. A surface at the screen edge
 * tests this under its own iui_push_edge_clip(), not the clip of a window it is
 * begun in.
 */
bool iui_overlay_pressed_outside(iui_context *ctx,
                                 const void *owner,
                                 iui_rect_t rect,
                                 iui_rect_t also);

/* Close @owner and the overlays nested in it. No-op if not open. */
void iui_overlay_modal_release(iui_context *ctx, const void *owner);

/* Stack slot of @owner, or -1 if it holds no modal. */
static inline int iui_overlay_modal_find(const iui_context *ctx,
                                         const void *owner)
{
    for (int i = ctx->modal.depth - 1; i >= 0; i--) {
        if (ctx->modal.stack[i].owner == owner)
            return i;
    }
    return -1;
}

static inline bool iui_overlay_modal_owns(const iui_context *ctx,
                                          const void *owner)
{
    return iui_overlay_modal_find(ctx, owner) >= 0;
}

/* True, and the key is consumed, if @owner is the topmost modal and the key
 * pressed this frame is Escape: the owner should close
 */
static inline bool iui_overlay_escape(iui_context *ctx, const void *owner)
{
    if (ctx->key_pressed != IUI_KEY_ESCAPE ||
        iui_overlay_modal_find(ctx, owner) != ctx->modal.depth - 1)
        return false;
    ctx->key_pressed = IUI_KEY_NONE;
    /* A press of this frame was meant for the overlay that is closing */
    if (ctx->mouse_pressed & IUI_MOUSE_LEFT)
        iui_consume_left_click(ctx);
    return true;
}

/* iui_overlay_escape() for an overlay whose begin returns at once when it
 * closes: also releases @owner's modal, as its caller would after the close.
 */
static inline bool iui_overlay_escape_end(iui_context *ctx, const void *owner)
{
    if (!iui_overlay_escape(ctx, owner))
        return false;
    iui_overlay_modal_end(ctx, owner, false);
    return true;
}

/* Like iui_overlay_escape() for a surface that is a modal when @modal and a
 * standard one otherwise. A standard surface owns no modal, so it takes the key
 * only while no modal is open: what is open above it closes first. It has no
 * press of this frame to hand over, as a surface with a scrim does.
 */
static inline bool iui_surface_escape(iui_context *ctx,
                                      const void *owner,
                                      bool modal)
{
    if (modal)
        return iui_overlay_escape(ctx, owner);
    if (ctx->key_pressed != IUI_KEY_ESCAPE || ctx->modal.depth != 0)
        return false;
    ctx->key_pressed = IUI_KEY_NONE;
    return true;
}

/* @state, of a widget in the content of the overlay drawing now, is a press
 * that may act on it (see iui_modal_press_armed()).
 */
static inline bool iui_overlay_pressed(const iui_context *ctx,
                                       iui_state_t state)
{
    return state == IUI_STATE_PRESSED && iui_modal_press_armed(ctx);
}

/* Like iui_overlay_pressed(), and consume the click so it reaches nothing else,
 * including through its release once the overlay has closed.
 */
static inline bool iui_overlay_clicked(iui_context *ctx, iui_state_t state)
{
    if (!iui_overlay_pressed(ctx, state))
        return false;
    iui_consume_left_click(ctx);
    return true;
}

/* The left click released this frame both started and ended on the part of
 * @rect the clip shows, with no modal or surface above it taking either point.
 * The pointer may have moved on before the frame ran, so hover says nothing
 * about where the click ended.
 */
static inline bool iui_released_on(const iui_context *ctx, iui_rect_t rect)
{
    if (!(ctx->mouse_released & IUI_MOUSE_LEFT) || iui_modal_blocks_input(ctx))
        return false;
    iui_rect_t visible = iui_clip_visible(ctx, rect);
    return iui_visible_reaches(ctx, &visible, ctx->left_release_press_pos) &&
           iui_visible_reaches(ctx, &visible, ctx->left_release_pos);
}

/* Hit-test a text action (snackbar, banner, rich tooltip) that acts on the left
 * release of a press that also started on it, so dragging onto the action does
 * not click it. @state, for drawing, comes from iui_get_component_state(); the
 * click is judged by iui_released_on(), so an open modal or a covering surface
 * blocks the action like any other widget.
 *
 * Returns true when the action is clicked.
 */
static inline bool iui_release_action(iui_context *ctx,
                                      iui_rect_t rect,
                                      iui_state_t *state)
{
    *state = iui_get_component_state(ctx, rect, false);
    return iui_released_on(ctx, rect);
}

/* Scrim behind a modal sheet, drawer, dialog or picker, faded in with its
 * @progress (0-1): the theme's scrim color at IUI_SCRIM_ALPHA, scaled by the
 * alpha of that color
 */
static inline void iui_draw_scrim(iui_context *ctx,
                                  iui_rect_t rect,
                                  float progress)
{
    float theme_alpha = (float) (ctx->colors.scrim >> 24) * (1.f / 255.f);
    iui_emit_box(
        ctx, rect, 0.f,
        iui_state_layer(ctx->colors.scrim,
                        (uint8_t) (IUI_SCRIM_ALPHA * theme_alpha * progress)));
}

/* The scrim of a dialog or picker that has closed, faded out by the owner's
 * @scrim progress over the frames after it closed. Draws nothing once the
 * progress is 0, and blocks no input: its modal is already released.
 */
static inline void iui_modal_scrim_fade_out(iui_context *ctx,
                                            float *scrim,
                                            float screen_width,
                                            float screen_height)
{
    if (*scrim <= 0.f)
        return;
    iui_anim_step(scrim, false, ctx->delta_time);
    if (*scrim > 0.f)
        iui_draw_scrim(ctx, (iui_rect_t) {0, 0, screen_width, screen_height},
                       *scrim);
}

/* Draw a @width x @height modal surface (dialogs, pickers) centered on the
 * screen for the modal owner drawing now: block input behind it, then draw the
 * scrim, faded in by the owner's @scrim progress (stepped here, 0 when opened),
 * elevation shadow and container.
 *
 * Returns the surface rectangle.
 */
static inline iui_rect_t iui_modal_surface(iui_context *ctx,
                                           float width,
                                           float height,
                                           float corner,
                                           float screen_width,
                                           float screen_height,
                                           float *scrim)
{
    iui_anim_step(scrim, true, ctx->delta_time);
    iui_rect_t rect = {(screen_width - width) * 0.5f,
                       (screen_height - height) * 0.5f, width, height};
    iui_register_blocking_region(ctx, rect);
    iui_draw_scrim(ctx, (iui_rect_t) {0, 0, screen_width, screen_height},
                   *scrim);
    iui_draw_shadow(ctx, rect, corner, IUI_ELEVATION_3);
    iui_emit_box(ctx, rect, corner, ctx->colors.surface_container_high);
    return rect;
}

/* Draw a button with a centered label @label_w wide in @fg, on a @bg container
 * if @filled, with its state layer.
 *
 * Returns the interaction state; overlays act on it through
 * iui_overlay_clicked().
 */
static inline iui_state_t iui_label_button(iui_context *ctx,
                                           iui_rect_t rect,
                                           float corner,
                                           const char *label,
                                           float label_w,
                                           bool filled,
                                           uint32_t bg,
                                           uint32_t fg)
{
    iui_state_t state = iui_get_component_state(ctx, rect, false);
    if (filled)
        iui_emit_box(ctx, rect, corner, bg);
    iui_draw_hover_layer(ctx, rect, corner, fg, state);
    iui_draw_text_centered_w(ctx, rect, label, label_w, fg);
    return state;
}

/* Dialog action button: filled primary or text style */
static inline iui_state_t iui_dialog_button(iui_context *ctx,
                                            iui_rect_t rect,
                                            float corner,
                                            const char *label,
                                            float label_w,
                                            bool filled)
{
    return iui_label_button(
        ctx, rect, corner, label, label_w, filled, ctx->colors.primary,
        filled ? ctx->colors.on_primary : ctx->colors.primary);
}

/* Draw a circular icon action (close, back, clear, ...) centered in @rect.
 * Returns the interaction state of @rect.
 */
static inline iui_state_t iui_icon_action(iui_context *ctx,
                                          iui_rect_t rect,
                                          const char *icon,
                                          float icon_size,
                                          uint32_t layer_color,
                                          uint32_t icon_color)
{
    iui_state_t state = iui_get_component_state(ctx, rect, false);
    iui_draw_hover_layer(ctx, rect, fminf(rect.width, rect.height) * 0.5f,
                         layer_color, state);
    iui_draw_icon(ctx, rect.x + rect.width * 0.5f, rect.y + rect.height * 0.5f,
                  icon_size, icon, icon_color);
    return state;
}

/* Paint the full-screen surface of the overlay drawing now (search view,
 * full-screen dialog), blocking input on the whole screen, with a leading @icon
 * action (close, back) at @padding in a header of @header_h.
 *
 * Returns true if that action was clicked; the click is consumed.
 */
static inline bool iui_fullscreen_surface(iui_context *ctx,
                                          float screen_width,
                                          float screen_height,
                                          float header_h,
                                          float padding,
                                          const char *icon,
                                          float icon_size)
{
    iui_rect_t screen = {0, 0, screen_width, screen_height};
    iui_register_blocking_region(ctx, screen);
    iui_emit_box(ctx, screen, 0.f, ctx->colors.surface);

    float target = IUI_ICON_BUTTON_TOUCH_TARGET;
    iui_rect_t rect = {padding, (header_h - target) * 0.5f, target, target};
    return iui_overlay_clicked(ctx,
                               iui_icon_action(ctx, rect, icon, icon_size,
                                               ctx->colors.on_surface_variant,
                                               ctx->colors.on_surface_variant));
}

/* MD3 FAB dimensions for a size variant (shared by FAB, navigation rail and
 * bottom app bar FABs).
 */
typedef struct {
    float size, corner, icon;
} iui_fab_metrics_t;

static inline iui_fab_metrics_t iui_fab_metrics(iui_fab_size_t size)
{
    switch (size) {
    case IUI_FAB_SMALL:
        return (iui_fab_metrics_t) {IUI_FAB_SMALL_SIZE,
                                    IUI_FAB_SMALL_CORNER_RADIUS,
                                    IUI_FAB_SMALL_ICON_SIZE};
    case IUI_FAB_LARGE:
        return (iui_fab_metrics_t) {IUI_FAB_LARGE_SIZE,
                                    IUI_FAB_LARGE_CORNER_RADIUS,
                                    IUI_FAB_LARGE_ICON_SIZE};
    case IUI_FAB_STANDARD:
    default:
        return (iui_fab_metrics_t) {IUI_FAB_SIZE, IUI_FAB_CORNER_RADIUS,
                                    IUI_FAB_ICON_SIZE};
    }
}

/* Draw a FAB's primary container with its @state layer, and return the content
 * (icon and label) color to draw on it. Elevation is the caller's.
 */
static inline uint32_t iui_fab_container(iui_context *ctx,
                                         iui_rect_t rect,
                                         float corner,
                                         iui_state_t state)
{
    uint32_t content = ctx->colors.on_primary_container;
    iui_emit_box(ctx, rect, corner, ctx->colors.primary_container);
    iui_draw_hover_layer(ctx, rect, corner, content, state);
    return content;
}

/* END shared widget helpers */

#endif /* IUI_INTERNAL_H */
