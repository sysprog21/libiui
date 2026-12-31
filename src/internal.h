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

#include <assert.h>
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

/* Assert macro that is invisible to the Clang Static Analyzer. Preserves
 * debug-mode abort and release-mode recovery (defense-in-depth) without
 * triggering alpha.deadcode.UnreachableCode false positives.
 */
#ifdef __clang_analyzer__
#define IUI_ASSERT(cond) \
    do {                 \
    } while (0)
#else
#define IUI_ASSERT(cond) assert(cond)
#endif

#include <iui_config.h>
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

/* Performance optimization constants */
#ifndef IUI_TEXT_CACHE_SIZE
#define IUI_TEXT_CACHE_SIZE 64 /* text width cache entries */
#endif
#ifndef IUI_TEXT_CACHE_PROBE_LEN
#define IUI_TEXT_CACHE_PROBE_LEN 4 /* linear probing length */
#endif
#ifndef IUI_TEXT_CACHE_DECAY_COUNT
#define IUI_TEXT_CACHE_DECAY_COUNT 4 /* entries to age per frame */
#endif

#define IUI_TEXT_CACHE_KEY_SIZE 64

/* Text cache uses (size - 1) bitmask for indexing; must be power of two */
_Static_assert(IUI_TEXT_CACHE_SIZE > 0 &&
                   (IUI_TEXT_CACHE_SIZE & (IUI_TEXT_CACHE_SIZE - 1)) == 0,
               "IUI_TEXT_CACHE_SIZE must be a power of two");

_Static_assert(IUI_TEXT_CACHE_PROBE_LEN > 0, "Text cache must probe a slot");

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
static inline void iui_expand_touch_target_w(iui_rect_t *r, float min_width)
{
    if (r->width < min_width) {
        float expand = (min_width - r->width) * 0.5f;
        r->x -= expand;
        r->width = min_width;
    }
}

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
    iui_expand_touch_target_w(r, min_size);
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
} iui_window;

typedef struct {
    float value_key0, value_key1;
    uint32_t color_key0, color_key1;
    bool key0_to_key1;
    float t;
    void *widget;
    uint32_t button_id;
} iui_animation;

typedef struct {
    uint32_t button_id;
    float t;
} iui_hover;

typedef struct {
    iui_rect_t stack[IUI_CLIP_STACK_SIZE];
    int depth;
} iui_clip_state;

/* Blocking region registered by a non-modal surface (standard sheet or drawer).
 * Regions are read one frame later, so the bounds a surface drew last frame
 * shield whatever is rendered beneath it this frame.
 */
typedef struct {
    iui_rect_t bounds; /* Area the surface covers */
    int layer_id;      /* Stable ID of the surface layer that owns it */
} iui_block_region_t;

/* Input layer state (internal, managed by context)
 *
 * A layer is a non-modal surface currently being drawn. Its ID is owned by the
 * surface state (e.g. iui_bottom_sheet_state.layer_id), so it stays the same
 * from frame to frame and last frame's regions can be matched against the layer
 * drawing now. Modal overlays do not use layers; they block input through the
 * modal owner stack (iui_modal_state).
 */
typedef struct {
    /* Double-buffered regions: write to current, read from previous */
    iui_block_region_t regions[2][IUI_MAX_BLOCKING_REGIONS];
    int region_count[2]; /* Count per buffer */
    int current_buffer;  /* 0 or 1, swapped each frame */

    int layer_stack[IUI_MAX_INPUT_LAYERS]; /* IDs of surfaces being drawn */
    int layer_depth;                       /* Current stack depth */
    int next_layer_id;                     /* Last ID handed out */
} iui_layer_state_t;

/* Maximum number of modal owners open at once. Nesting is shallow in practice
 * (e.g. a dropdown inside a full-screen dialog), so a small fixed stack keeps
 * the context size bounded.
 */
#define IUI_MODAL_STACK_DEPTH 4

/* One open modal overlay. Built-in overlays are identified by their state
 * pointer; user modals (iui_begin_modal) have a NULL owner and are identified
 * by the hash of their name.
 */
typedef struct {
    const void *owner;      /* built-in overlay instance, NULL for user modal */
    uint32_t id;            /* hash of the modal's identifier */
    uint32_t renewed_frame; /* frame in which the owner last began */
    int frames_since_open;  /* 0 in the frame it opened, then 1 */
    int parent;             /* 1-based slot it was opened inside, 0 = none */
    int prev_rendering;     /* modal.rendering to restore when it ends */
    bool clicked_inside;    /* current left click was pressed inside it */
    bool released_inside;   /* left button was released inside it this frame */
    bool ignore_release;    /* left button was down when it opened */
} iui_modal_entry;

/* Modal owner stack, ordered by opening time. An owner opened while another
 * owner's content is being drawn is nested in it (parent); one opened from
 * outside any modal is a top-level sibling. Only the top owner's content
 * receives input; every owner below it, and everything outside the modals, is
 * blocked.
 */
typedef struct {
    iui_modal_entry stack[IUI_MODAL_STACK_DEPTH];
    int depth;      /* number of open owners, 0 = no modal */
    int rendering;  /* 1-based slot of the owner drawing now, 0 = none */
    uint32_t frame; /* frame counter used to detect orphaned owners */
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
} iui_grid_state;

typedef struct {
    iui_box_config_t config;
    float origin_x, origin_y;             /* content area origin */
    float content_w, content_h;           /* available content area */
    float computed[IUI_MAX_BOX_CHILDREN]; /* resolved main-axis sizes */
    int child_index;                      /* current child */
    float next_pos;                       /* cursor along main axis */
    float resolved_cross;                 /* cross-axis size used at begin */
    iui_rect_t saved_layout;              /* parent layout to restore */
} iui_box_entry_t;

/* Performance optimization structures */

/* Per-frame ink-bounds tracking: union bounding box of all draw calls, each
 * clipped to the clip rect active at the call. Backend can use this to blit
 * only the drawn region instead of the full framebuffer. Reset each frame in
 * iui_begin_frame().
 */
typedef struct {
    float min_x, min_y, max_x, max_y;
    float clip_x0, clip_y0, clip_x1, clip_y1; /* current_clip as floats */
    bool valid; /* false = no draw calls this frame */
    bool enabled;
} iui_ink_bounds_t;

/* Text width cache entry */
typedef struct {
    uint32_t hash; /* 0 = empty slot */
    char text[IUI_TEXT_CACHE_KEY_SIZE];
    /* font size at cache time (prevents cross-size poisoning) */
    float font_height;
    float width;  /* cached width */
    uint8_t hits; /* usage counter for eviction */
} iui_text_cache_entry;

/* Text width cache state */
typedef struct {
    iui_text_cache_entry entries[IUI_TEXT_CACHE_SIZE];
    int hits, misses;       /* statistics */
    unsigned int decay_idx; /* next entry to decay (amortized) */
    bool enabled;
} iui_text_cache_state;

/* Per-frame tracking of the focused text field and the active slider - prevents
 * stale state for conditionally hidden widgets (see core.c).
 */
typedef struct {
    const void *edit_at_begin; /* focused_edit when the frame began */
    uint32_t slider_at_begin;  /* masked active slider when the frame began */
    bool edit_seen;            /* the focused field was drawn this frame */
    bool slider_seen;          /* the active slider was drawn this frame */
} iui_field_tracking;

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
    iui_window *current_window;
    float font_height, padding, row_height, corner, delta_time;

    /* HOT PATH - Input (accessed every frame) */
    iui_vec2 mouse_pos;
    int key_pressed, char_input;
    uint8_t mouse_pressed, mouse_held, mouse_released, modifiers;
    bool suppress_left_release;
    iui_vec2 left_press_pos; /* pointer position at the latest left press */
    /* Press position of the left click released this frame. It differs from
     * left_press_pos when a release and the next press share a frame.
     */
    iui_vec2 left_release_press_pos;

    /* WARM PATH - Modal and Input Layer */
    iui_modal_state modal;
    iui_layer_state_t input_layer;

    /* WARM PATH - Animation and Interaction */
    iui_animation animation;
    iui_hover hover;
    iui_window *dragging_window;
    iui_vec2 dragging_offset;

    /* WARM PATH - Text Editing (ptr -> size_t -> float to avoid padding) */
    void *focused_edit;
    size_t selection_start;
    float cursor_blink;

    /* WARM PATH - Clipping */
    iui_clip_state clip;
    iui_clip_rect current_clip;

    /* WARM PATH - Focus System (counters only, arrays moved to COLD) */
    uint32_t focused_widget_id;
    uint32_t focused_key; /* name key (iui_label_id) of the focused widget */
    int focus_count, focus_index, focus_navigation_direction;
    int frame_id_count; /* entries in frame_ids */
    /* Primitives drawn so far (wrapping), so a grid tells whether its current
     * cell holds anything
     */
    unsigned draw_count;

    /* COOL PATH - Layout Systems */
    iui_grid_state grid;
    iui_box_entry_t box_stack[IUI_MAX_BOX_DEPTH];
    int box_depth; /* 0 = no active box */
    float
        window_content_min_width; /* Max content width requirement this frame */

    /* COOL PATH - Layout Mode Flags (grouped to avoid per-struct padding) */
    bool in_grid, focus_navigation_pending, focus_by_name_pending,
        appbar_active;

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


    /* COOL PATH - Scroll State */
    iui_scroll_state *active_scroll;
    iui_scroll_state *scroll_dragging;
    iui_rect_t scroll_viewport;
    float scroll_content_start_x, scroll_content_start_y,
        scroll_content_start_width;
    float scroll_wheel_dx, scroll_wheel_dy, scroll_drag_offset;

    /* COLD PATH - Typography and Token Systems */
    const iui_vector_t *vector;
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
    uint32_t frame_ids[IUI_MAX_FOCUSABLE_WIDGETS];  /* widget IDs this frame */
    /* Bit (id % 256) set for each ID in frame_ids, so a new ID is usually known
     * to be unused without scanning them
     */
    uint64_t frame_id_filter[4];

    /* COLD PATH - ID Stack and String Buffer */
    uint32_t id_stack[IUI_ID_STACK_SIZE];
    int id_stack_index;
    char string_buffer[IUI_STRING_BUFFER_SIZE];

    /* PERFORMANCE SYSTEMS - Optimization Caches */
    iui_ink_bounds_t ink_bounds;
    iui_text_cache_state text_cache;
    iui_field_tracking field_tracking;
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

static inline bool iui_rect_intersects(iui_rect_t a, iui_rect_t b)
{
    return a.width > 0.f && a.height > 0.f && b.width > 0.f && b.height > 0.f &&
           a.x < b.x + b.width && b.x < a.x + a.width && a.y < b.y + b.height &&
           b.y < a.y + a.height;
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

/* Core internal functions (iui_core.c) */

/* Append bytes to an FNV-1a hash. */
static inline uint32_t iui_hash_extend(uint32_t hash,
                                       const void *data,
                                       size_t length)
{
    const unsigned char *bytes = data;
    for (size_t i = 0; i < length; ++i)
        hash = (hash ^ bytes[i]) * 0x01000193u;
    return hash;
}

static inline uint32_t iui_hash(const void *data, size_t length)
{
    return iui_hash_extend(0x811c9dc5u, data, length);
}

static inline uint32_t iui_hash_str(const char *str)
{
    return str ? iui_hash(str, strlen(str)) : iui_hash(NULL, 0);
}

/* Quantize signed positions and hash the axes in order. */
static inline uint32_t iui_hash_pos(float x, float y)
{
    const float limit = 2000000.f;
    int32_t coords[] = {
        (int32_t) (clamp_float(-limit, limit, isnan(x) ? 0.f : x) * 1000.f),
        (int32_t) (clamp_float(-limit, limit, isnan(y) ? 0.f : y) * 1000.f),
    };
    return iui_hash(coords, sizeof(coords));
}

static inline uint32_t iui_id_seed(const iui_context *ctx)
{
    if (ctx->id_stack_index > 0)
        return ctx->id_stack[ctx->id_stack_index - 1];
    return 0x811c9dc5u;
}

static inline uint32_t iui_label_id(const iui_context *ctx, const char *label)
{
    uint32_t id =
        iui_hash_extend(iui_id_seed(ctx), label, label ? strlen(label) : 0);
    return id ? id : 1;
}

/* Base identity of a labeled widget. Inside an iui_push_id() scope it is the
 * label within that scope, so it survives layout changes; outside any scope
 * the window and position are mixed in. iui_widget_register() makes the ID
 * unique within the frame.
 */
static inline uint32_t iui_widget_id(const iui_context *ctx,
                                     const char *label,
                                     iui_rect_t rect)
{
    uint32_t id = iui_label_id(ctx, label);
    if (ctx->id_stack_index > 0)
        return id;

    uint32_t key[] = {
        ctx->current_window ? ctx->current_window->id : 0,
        iui_hash_pos(rect.x, rect.y),
    };
    id = iui_hash_extend(id, key, sizeof(key));
    return id ? id : 1;
}

/* Color blending - clamp t to [0,1] to prevent integer overflow */
static inline uint32_t lerp_color(uint32_t a, uint32_t b, float t)
{
    /* Clamp t to valid range to prevent overflow in integer math */
    if (t <= 0.f)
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

/* Count UTF-8 code points in a string (not bytes) */
static inline size_t iui_utf8_strlen(const char *buffer)
{
    size_t count = 0;
    for (; *buffer; buffer++)
        if (!iui_utf8_is_continuation((unsigned char) *buffer))
            count++;
    return count;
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

/* Snap @pos, clamped to @len, back to a code point boundary */
static inline size_t iui_utf8_clamp_pos(const char *buffer,
                                        size_t pos,
                                        size_t len)
{
    return pos >= len ? len : iui_utf8_start(buffer, pos);
}

/* Replace a span whose endpoints are UTF-8 boundaries. */
static inline size_t iui_edit_insert(char *buffer,
                                     size_t size,
                                     size_t len,
                                     size_t start,
                                     size_t end,
                                     uint32_t codepoint)
{
    char encoded[4];
    size_t count = iui_utf8_encode(codepoint, encoded);
    if (count >= size - (len - (end - start)))
        return 0;

    memmove(buffer + start + count, buffer + end, len - end + 1);
    memcpy(buffer + start, encoded, count);
    return count;
}

/* Common text edit input processing (reduces code duplication)
 * Returns true if text was modified, also updates cursor position.
 * Handles: char input, backspace, delete, cursor movement, home/end.
 * Caller should clear ctx->key_pressed and ctx->char_input after if needed.
 * UTF-8 aware: cursor movement and deletion respect multi-byte sequences.
 */
static inline bool iui_process_text_input(iui_context *ctx,
                                          char *buffer,
                                          size_t buffer_size,
                                          size_t *cursor,
                                          bool handle_word_nav)
{
    if (!iui_edit_buffer_valid(buffer, buffer_size))
        return false;

    bool modified = false;
    size_t len = strlen(buffer);
    size_t pos = iui_utf8_clamp_pos(buffer, *cursor, len);
    *cursor = pos;

    if (ctx->char_input >= 32) {
        size_t inserted = iui_edit_insert(buffer, buffer_size, len, pos, pos,
                                          ctx->char_input);
        pos += inserted;
        len += inserted;
        *cursor = pos;
        modified = inserted > 0;
    }

    /* Key handling with UTF-8 awareness */
    switch (ctx->key_pressed) {
    case IUI_KEY_BACKSPACE:
        if (pos > 0 && len > 0) {
            /* Find previous code point boundary and delete */
            size_t prev_pos = iui_utf8_prev(buffer, pos);
            memmove(buffer + prev_pos, buffer + pos, len - pos + 1);
            *cursor = prev_pos;
            modified = true;
        }
        break;
    case IUI_KEY_DELETE:
        if (pos < len) {
            /* Find next code point boundary and delete */
            size_t next_pos = iui_utf8_next(buffer, pos, len);
            memmove(buffer + pos, buffer + next_pos, len - next_pos + 1);
            modified = true;
        }
        break;
    case IUI_KEY_LEFT:
        if (pos > 0) {
            if (handle_word_nav && (ctx->modifiers & IUI_MOD_CTRL)) {
                /* Ctrl+Left: skip whitespace then word (UTF-8 aware) */
                while (*cursor > 0) {
                    size_t prev = iui_utf8_prev(buffer, *cursor);
                    uint32_t cp = iui_utf8_decode(buffer, prev, len);
                    if (cp != ' ' && cp != '\t')
                        break;
                    *cursor = prev;
                }
                while (*cursor > 0) {
                    size_t prev = iui_utf8_prev(buffer, *cursor);
                    uint32_t cp = iui_utf8_decode(buffer, prev, len);
                    if (!iui_utf8_is_word_char(cp))
                        break;
                    *cursor = prev;
                }
            } else {
                *cursor = iui_utf8_prev(buffer, pos);
            }
        }
        break;
    case IUI_KEY_RIGHT:
        if (pos < len) {
            if (handle_word_nav && (ctx->modifiers & IUI_MOD_CTRL)) {
                /* Ctrl+Right: skip word then whitespace (UTF-8 aware) */
                while (*cursor < len) {
                    uint32_t cp = iui_utf8_decode(buffer, *cursor, len);
                    if (!iui_utf8_is_word_char(cp))
                        break;
                    *cursor = iui_utf8_next(buffer, *cursor, len);
                }
                while (*cursor < len) {
                    uint32_t cp = iui_utf8_decode(buffer, *cursor, len);
                    if (cp != ' ' && cp != '\t')
                        break;
                    *cursor = iui_utf8_next(buffer, *cursor, len);
                }
            } else {
                *cursor = iui_utf8_next(buffer, pos, len);
            }
        }
        break;
    case IUI_KEY_HOME:
        *cursor = 0;
        break;
    case IUI_KEY_END:
        *cursor = len;
        break;
    default:
        break;
    }

    return modified;
}

/* Text rendering helpers (implemented in iui_draw.c) */
float iui_get_text_width(iui_context *ctx, const char *text);
float iui_get_codepoint_width(iui_context *ctx, uint32_t cp);
void iui_internal_draw_text(iui_context *ctx,
                            float x,
                            float y,
                            const char *text,
                            uint32_t color);
void draw_align_text(iui_context *ctx,
                     const iui_rect_t *rect,
                     const char *text,
                     uint32_t srgb_color,
                     iui_text_alignment_t alignment);

/* Icon rendering helpers (implemented in icons.c) */
void iui_draw_icon_check(iui_context *ctx,
                         float cx,
                         float cy,
                         float size,
                         uint32_t color);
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

/* Width of @text in the built-in vector font at @font_height. Widgets measure
 * through iui_get_text_width(), which uses the renderer and the text cache.
 */
float iui_text_width_vec(const char *text, float font_height);

/* Typography, shape, and spacing token presets (defined in iui_core.c) */
extern const iui_typography_scale iui_typography_scale_default;
extern const iui_typography_scale iui_typography_scale_dense;
extern const iui_shape_tokens iui_shape_tokens_default;
extern const iui_shape_tokens iui_shape_tokens_compact;

/* Draw internal functions (iui_draw.c) */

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

/* Draw focus ring around a rect (called internally by widgets)
 *
 * Uses primary color with 3dp width and 2dp offset per MD3 spec
 */
void iui_draw_focus_ring(iui_context *ctx,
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

/* Icon drawing functions (iui_icons.c)
 *
 * Icon functions are static within iui_icons.c and only used by textfield/FAB
 */

/* Event system functions (event.c) */

/* Frame start: clear per-frame input state */
void iui_input_frame_begin(iui_context *ctx);

/* Input layer system functions (core.c) */

/* Frame start: swap double buffers and reset registration counter */
void iui_input_layer_frame_begin(iui_context *ctx);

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
 * is drawing, the region is not stored (modals block through the owner stack);
 * a left press or release inside it instead counts as inside that modal, so
 * empty modal background does not dismiss it.
 * Returns false if IUI_MAX_BLOCKING_REGIONS is reached.
 */
bool iui_register_blocking_region(iui_context *ctx, iui_rect_t bounds);

/* True if the pointer, when inside @bounds, may interact with the content being
 * drawn now: no modal blocks it and no surface registered last frame covers the
 * pointer unless that surface is the one drawing now.
 */
bool iui_should_process_input(const iui_context *ctx, iui_rect_t bounds);

/* Modal owner stack (modal.c) */

/* The pointer is over content of the owner drawing now (the top one): note a
 * left press or release there as inside it, for iui_modal_should_close().
 */
static inline void iui_modal_note_inside(iui_context *ctx)
{
    iui_modal_entry *e = &ctx->modal.stack[ctx->modal.rendering - 1];
    if (ctx->mouse_pressed & IUI_MOUSE_LEFT)
        e->clicked_inside = true;
    if (ctx->mouse_released & IUI_MOUSE_LEFT)
        e->released_inside = true;
}

/* Frame hooks: age owners at frame start; at frame end release every owner that
 * did not begin this frame (its widget stopped being drawn).
 */
void iui_modal_frame_begin(iui_context *ctx);
void iui_modal_frame_end(iui_context *ctx);

/* Focus system functions (iui_core.c) */

/* Identify a labeled focusable widget drawn at @rect and register it for
 * keyboard focus. Equal base IDs within one frame (a label repeated in the same
 * iui_push_id() scope) get distinct IDs in draw order.
 *
 * Returns the ID.
 */
uint32_t iui_widget_register(iui_context *ctx,
                             const char *label,
                             iui_rect_t rect);
void iui_process_focus_navigation(iui_context *ctx);
bool iui_widget_is_focused(const iui_context *ctx, uint32_t id);

/* Layout internal functions (iui_layout.c) */

/* Performance optimization functions (draw.c, layout.c) */

/* Ink-bounds tracking - internal functions (draw.c)
 *
 * Tracks the union bounding box of all draw calls within a frame.
 *
 * Note: iui_ink_bounds_enable/get are public in iui.h
 */
void iui_ink_bounds_reset(iui_context *ctx);

/*
 * Branchless accumulation: reset initializes bounds to FLT_MAX/-FLT_MAX
 * so the first extend unconditionally wins all comparisons. Eliminates the
 * per-call 'valid' branch on Arm Cortex-M pipeline.
 */
/* Make @clip the clip that draw calls (and the ink bounds) are limited to */
static inline void iui_set_current_clip(iui_context *ctx, iui_clip_rect clip)
{
    ctx->current_clip = clip;
    ctx->ink_bounds.clip_x0 = clip.minx;
    ctx->ink_bounds.clip_y0 = clip.miny;
    ctx->ink_bounds.clip_x1 = clip.maxx;
    ctx->ink_bounds.clip_y1 = clip.maxy;
}

static inline void iui_ink_bounds_extend(iui_context *ctx,
                                         float x,
                                         float y,
                                         float w,
                                         float h)
{
    /* Every box, line, circle and arc the library draws passes here */
    ctx->draw_count++;
    if (!ctx->ink_bounds.enabled)
        return;

    /* Reject NaN/Inf early: NaN silently fails all comparisons (leaving bounds
     * untouched) and Inf corrupts the bounding box geometry. isfinite() is C99
     * <math.h>, typically a compiler builtin on ARM.
     */
    float x1 = x + w, y1 = y + h;
    if (!isfinite(x) || !isfinite(y) || !isfinite(x1) || !isfinite(y1))
        return;

    /* Normalize: handle negative width/height */
    if (w < 0) {
        float t = x;
        x = x1;
        x1 = t;
    }
    if (h < 0) {
        float t = y;
        y = y1;
        y1 = t;
    }

    /* Only the part inside the active clip reaches the target */
    const iui_ink_bounds_t *ink = &ctx->ink_bounds;
    if (x < ink->clip_x0)
        x = ink->clip_x0;
    if (y < ink->clip_y0)
        y = ink->clip_y0;
    if (x1 > ink->clip_x1)
        x1 = ink->clip_x1;
    if (y1 > ink->clip_y1)
        y1 = ink->clip_y1;
    if (x >= x1 || y >= y1)
        return;

    if (x < ctx->ink_bounds.min_x)
        ctx->ink_bounds.min_x = x;
    if (y < ctx->ink_bounds.min_y)
        ctx->ink_bounds.min_y = y;
    if (x1 > ctx->ink_bounds.max_x)
        ctx->ink_bounds.max_x = x1;
    if (y1 > ctx->ink_bounds.max_y)
        ctx->ink_bounds.max_y = y1;
    ctx->ink_bounds.valid = true;
}

static inline void iui_emit_box(iui_context *ctx,
                                iui_rect_t rect,
                                float radius,
                                uint32_t color)
{
    iui_ink_bounds_extend(ctx, rect.x, rect.y, rect.width, rect.height);
    ctx->renderer.draw_box(rect, radius, color, ctx->renderer.user);
}

void iui_text_cache_frame_end(iui_context *ctx);

/* Date/time, Dialog, and Internal widget implementations */

/* Macro for MD3 typography functions */

#define IUI_DEFINE_TEXT_FUNC(name, size_field)                              \
    void iui_text_##name(iui_context *ctx, iui_text_alignment_t alignment,  \
                         const char *string, ...)                           \
    {                                                                       \
        if (!ctx || !ctx->current_window || !string)                        \
            return;                                                         \
        va_list args;                                                       \
        va_start(args, string);                                             \
        int written = vsnprintf(ctx->string_buffer, IUI_STRING_BUFFER_SIZE, \
                                string, args);                              \
        if (written >= IUI_STRING_BUFFER_SIZE)                              \
            ctx->string_buffer[IUI_STRING_BUFFER_SIZE - 1] = '\0';          \
        va_end(args);                                                       \
        iui_text_with_size(ctx, alignment, ctx->string_buffer,              \
                           ctx->typography.size_field);                     \
    }

/* Stub macro for typography functions when CONFIG_FEATURE_TYPOGRAPHY disabled.
 * Properly formats variadic arguments and forwards to draw_align_text(). */
#define IUI_DEFINE_TEXT_STUB(name)                                          \
    void iui_text_##name(iui_context *ctx, iui_text_alignment_t a,          \
                         const char *s, ...)                                \
    {                                                                       \
        if (!ctx || !ctx->current_window || !s)                             \
            return;                                                         \
        va_list args;                                                       \
        va_start(args, s);                                                  \
        int written =                                                       \
            vsnprintf(ctx->string_buffer, IUI_STRING_BUFFER_SIZE, s, args); \
        if (written >= IUI_STRING_BUFFER_SIZE)                              \
            ctx->string_buffer[IUI_STRING_BUFFER_SIZE - 1] = '\0';          \
        va_end(args);                                                       \
        draw_align_text(ctx, &ctx->layout, ctx->string_buffer,              \
                        ctx->colors.on_surface, a);                         \
    }


/* Current accessibility callbacks, or NULL if none is set (core.c) */
const iui_a11y_callbacks *iui_get_a11y_callbacks(const iui_context *ctx);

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
    IUI_MD3_COMP_COUNT
} iui_md3_comp_type_t;

/* Tracked component instance for validation */
typedef struct {
    iui_md3_comp_type_t type;
    iui_rect_t bounds;   /* Rendered bounds */
    float corner_radius; /* Applied corner radius */
    md3_violation_t violations;
} iui_md3_tracked_t;

/* Per-frame MD3 validation state */
typedef struct {
    iui_md3_tracked_t components[IUI_MD3_MAX_TRACKED];
    int count;
    int total_violations;
    float scale; /* DPI scale factor */
} iui_md3_validation_state_t;

/* Global validation state (thread-local in multi-threaded builds) */
extern iui_md3_validation_state_t g_md3_validation;

/* Begin frame validation - resets tracking */
static inline void iui_md3_frame_begin(float scale)
{
    g_md3_validation.count = 0;
    g_md3_validation.total_violations = 0;
    g_md3_validation.scale = (scale > 0.f) ? scale : 1.f;
}

/* Track a rendered component and validate against MD3 spec */
static inline void iui_md3_track(iui_md3_comp_type_t type,
                                 iui_rect_t bounds,
                                 float corner)
{
    if (g_md3_validation.count >= IUI_MD3_MAX_TRACKED)
        return;

    md3_violation_t v = MD3_OK;
    float scale = g_md3_validation.scale;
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
    case IUI_MD3_COMP_CHECKBOX:
    case IUI_MD3_COMP_RADIO:
    case IUI_MD3_COMP_SEGMENTED:
        v |= md3_check_touch_target(w, h, scale);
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
    default:
        break;
    }

    iui_md3_tracked_t *t =
        &g_md3_validation.components[g_md3_validation.count++];
    t->type = type;
    t->bounds = bounds;
    t->corner_radius = corner;
    t->violations = v;

    if (v != MD3_OK)
        g_md3_validation.total_violations++;
}

/* Get validation results for current frame */
static inline int iui_md3_get_violations(void)
{
    return g_md3_validation.total_violations;
}

/* Get tracked component count */
static inline int iui_md3_get_tracked_count(void)
{
    return g_md3_validation.count;
}

/* Get tracked component by index */
static inline const iui_md3_tracked_t *iui_md3_get_tracked(int index)
{
    if (index < 0 || index >= g_md3_validation.count)
        return NULL;
    return &g_md3_validation.components[index];
}

/* Convenience macros for widget instrumentation */
#define IUI_MD3_TRACK_BUTTON(rect, corner) \
    iui_md3_track(IUI_MD3_COMP_BUTTON, rect, corner)
#define IUI_MD3_TRACK_FAB_SMALL(rect, corner) \
    iui_md3_track(IUI_MD3_COMP_FAB_SMALL, rect, corner)
#define IUI_MD3_TRACK_FAB(rect, corner) \
    iui_md3_track(IUI_MD3_COMP_FAB, rect, corner)
#define IUI_MD3_TRACK_FAB_LARGE(rect, corner) \
    iui_md3_track(IUI_MD3_COMP_FAB_LARGE, rect, corner)
#define IUI_MD3_TRACK_CHIP(rect, corner) \
    iui_md3_track(IUI_MD3_COMP_CHIP, rect, corner)
#define IUI_MD3_TRACK_TEXTFIELD(rect, corner) \
    iui_md3_track(IUI_MD3_COMP_TEXTFIELD, rect, corner)
#define IUI_MD3_TRACK_SWITCH(rect, corner) \
    iui_md3_track(IUI_MD3_COMP_SWITCH, rect, corner)
#define IUI_MD3_TRACK_SLIDER(rect, corner) \
    iui_md3_track(IUI_MD3_COMP_SLIDER, rect, corner)
#define IUI_MD3_TRACK_TAB(rect, corner) \
    iui_md3_track(IUI_MD3_COMP_TAB, rect, corner)
#define IUI_MD3_TRACK_CHECKBOX(rect, corner) \
    iui_md3_track(IUI_MD3_COMP_CHECKBOX, rect, corner)
#define IUI_MD3_TRACK_RADIO(rect, corner) \
    iui_md3_track(IUI_MD3_COMP_RADIO, rect, corner)
#define IUI_MD3_TRACK_SEGMENTED(rect, corner) \
    iui_md3_track(IUI_MD3_COMP_SEGMENTED, rect, corner)
#define IUI_MD3_TRACK_SEARCH_BAR(rect, corner) \
    iui_md3_track(IUI_MD3_COMP_SEARCH_BAR, rect, corner)
#define IUI_MD3_TRACK_SIDE_SHEET(rect, corner) \
    iui_md3_track(IUI_MD3_COMP_SIDE_SHEET, rect, corner)
#define IUI_MD3_TRACK_CAROUSEL(rect, corner) \
    iui_md3_track(IUI_MD3_COMP_CAROUSEL, rect, corner)
#define IUI_MD3_TRACK_NAV_RAIL(rect, corner) \
    iui_md3_track(IUI_MD3_COMP_NAV_RAIL, rect, corner)
#define IUI_MD3_TRACK_NAV_RAIL_INDICATOR(rect, corner) \
    iui_md3_track(IUI_MD3_COMP_NAV_RAIL_INDICATOR, rect, corner)
#define IUI_MD3_TRACK_NAV_DRAWER(rect, corner) \
    iui_md3_track(IUI_MD3_COMP_NAV_DRAWER, rect, corner)
#define IUI_MD3_TRACK_NAV_BAR(rect, corner) \
    iui_md3_track(IUI_MD3_COMP_NAV_BAR, rect, corner)
#define IUI_MD3_TRACK_BOTTOM_APP_BAR(rect, corner) \
    iui_md3_track(IUI_MD3_COMP_BOTTOM_APP_BAR, rect, corner)
#define IUI_MD3_TRACK_MENU(rect, corner) \
    iui_md3_track(IUI_MD3_COMP_MENU, rect, corner)
#define IUI_MD3_TRACK_LIST_ITEM_ONE_LINE(rect, corner) \
    iui_md3_track(IUI_MD3_COMP_LIST_ITEM_ONE_LINE, rect, corner)
#define IUI_MD3_TRACK_LIST_ITEM_TWO_LINE(rect, corner) \
    iui_md3_track(IUI_MD3_COMP_LIST_ITEM_TWO_LINE, rect, corner)
#define IUI_MD3_TRACK_LIST_ITEM_THREE_LINE(rect, corner) \
    iui_md3_track(IUI_MD3_COMP_LIST_ITEM_THREE_LINE, rect, corner)
#define IUI_MD3_TRACK_SNACKBAR(rect, corner) \
    iui_md3_track(IUI_MD3_COMP_SNACKBAR, rect, corner)
#define IUI_MD3_TRACK_CARD(rect, corner) \
    iui_md3_track(IUI_MD3_COMP_CARD, rect, corner)
#define IUI_MD3_TRACK_DIALOG(rect, corner) \
    iui_md3_track(IUI_MD3_COMP_DIALOG, rect, corner)
#define IUI_MD3_TRACK_BOTTOM_SHEET(rect, corner) \
    iui_md3_track(IUI_MD3_COMP_BOTTOM_SHEET, rect, corner)
#define IUI_MD3_TRACK_TOOLTIP(rect, corner) \
    iui_md3_track(IUI_MD3_COMP_TOOLTIP, rect, corner)
#define IUI_MD3_TRACK_BANNER(rect, corner) \
    iui_md3_track(IUI_MD3_COMP_BANNER, rect, corner)

#else /* !IUI_MD3_RUNTIME_VALIDATION */

/* No-op stubs when validation disabled */
#define iui_md3_frame_begin(scale) ((void) 0)
#define iui_md3_track(type, bounds, corner) ((void) 0)
#define iui_md3_get_violations() (0)
#define iui_md3_get_tracked_count() (0)
#define iui_md3_get_tracked(index) ((void *) 0)

#define IUI_MD3_TRACK_BUTTON(rect, corner) ((void) 0)
#define IUI_MD3_TRACK_FAB_SMALL(rect, corner) ((void) 0)
#define IUI_MD3_TRACK_FAB(rect, corner) ((void) 0)
#define IUI_MD3_TRACK_FAB_LARGE(rect, corner) ((void) 0)
#define IUI_MD3_TRACK_CHIP(rect, corner) ((void) 0)
#define IUI_MD3_TRACK_TEXTFIELD(rect, corner) ((void) 0)
#define IUI_MD3_TRACK_SWITCH(rect, corner) ((void) 0)
#define IUI_MD3_TRACK_SLIDER(rect, corner) ((void) 0)
#define IUI_MD3_TRACK_TAB(rect, corner) ((void) 0)
#define IUI_MD3_TRACK_CHECKBOX(rect, corner) ((void) 0)
#define IUI_MD3_TRACK_RADIO(rect, corner) ((void) 0)
#define IUI_MD3_TRACK_SEGMENTED(rect, corner) ((void) 0)
#define IUI_MD3_TRACK_SEARCH_BAR(rect, corner) ((void) 0)
#define IUI_MD3_TRACK_SIDE_SHEET(rect, corner) ((void) 0)
#define IUI_MD3_TRACK_CAROUSEL(rect, corner) ((void) 0)
#define IUI_MD3_TRACK_NAV_RAIL(rect, corner) ((void) 0)
#define IUI_MD3_TRACK_NAV_RAIL_INDICATOR(rect, corner) ((void) 0)
#define IUI_MD3_TRACK_NAV_DRAWER(rect, corner) ((void) 0)
#define IUI_MD3_TRACK_NAV_BAR(rect, corner) ((void) 0)
#define IUI_MD3_TRACK_BOTTOM_APP_BAR(rect, corner) ((void) 0)
#define IUI_MD3_TRACK_MENU(rect, corner) ((void) 0)
#define IUI_MD3_TRACK_LIST_ITEM_ONE_LINE(rect, corner) ((void) 0)
#define IUI_MD3_TRACK_LIST_ITEM_TWO_LINE(rect, corner) ((void) 0)
#define IUI_MD3_TRACK_LIST_ITEM_THREE_LINE(rect, corner) ((void) 0)
#define IUI_MD3_TRACK_SNACKBAR(rect, corner) ((void) 0)
#define IUI_MD3_TRACK_CARD(rect, corner) ((void) 0)
#define IUI_MD3_TRACK_DIALOG(rect, corner) ((void) 0)
#define IUI_MD3_TRACK_BOTTOM_SHEET(rect, corner) ((void) 0)
#define IUI_MD3_TRACK_TOOLTIP(rect, corner) ((void) 0)
#define IUI_MD3_TRACK_BANNER(rect, corner) ((void) 0)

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
static inline void iui_draw_text_centered(iui_context *ctx,
                                          iui_rect_t rect,
                                          const char *text,
                                          uint32_t color)
{
    float text_w = iui_get_text_width(ctx, text);
    iui_internal_draw_text(ctx, rect.x + (rect.width - text_w) * 0.5f,
                           rect.y + (rect.height - ctx->font_height) * 0.5f,
                           text, color);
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
bool iui_overlay_modal_begin(iui_context *ctx,
                             const char *id,
                             const void *owner);

/* Stop drawing @owner's content (no-op unless @owner is the one drawing). */
void iui_overlay_modal_end(iui_context *ctx, const void *owner);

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

/* True if @owner is open with no other owner above it, i.e. its content
 * receives input and clicks outside it are its own to handle.
 */
static inline bool iui_overlay_modal_is_top(const iui_context *ctx,
                                            const void *owner)
{
    return ctx->modal.depth > 0 &&
           iui_overlay_modal_find(ctx, owner) == ctx->modal.depth - 1;
}

/* True once @owner is open and past the frame it opened in. Overlays act on
 * clicks only then, so the click that opened one cannot also act on it.
 */
static inline bool iui_overlay_modal_armed(const iui_context *ctx,
                                           const void *owner)
{
    int slot = iui_overlay_modal_find(ctx, owner);
    return slot >= 0 && ctx->modal.stack[slot].frames_since_open >= 1;
}

/* Hit-test a text action (snackbar, banner, rich tooltip) that acts on the left
 * release of a press that also started on it, so dragging onto the action does
 * not click it. The state comes from iui_get_component_state(), so an open
 * modal or a covering surface blocks the action like any other widget.
 * Returns true when the action is clicked.
 */
static inline bool iui_release_action(iui_context *ctx,
                                      iui_rect_t rect,
                                      iui_state_t *state)
{
    *state = iui_get_component_state(ctx, rect, false);
    return *state != IUI_STATE_DEFAULT &&
           (ctx->mouse_released & IUI_MOUSE_LEFT) &&
           in_rect(&rect, ctx->left_release_press_pos);
}

/* Begin a centered modal surface (dialogs, pickers): enter the modal, block
 * input behind @rect, then draw the scrim, elevation shadow and container.
 */
static inline void iui_modal_surface(iui_context *ctx,
                                     const char *modal_id,
                                     const void *owner,
                                     iui_rect_t rect,
                                     float corner,
                                     float screen_width,
                                     float screen_height)
{
    iui_overlay_modal_begin(ctx, modal_id, owner);
    iui_register_blocking_region(ctx, rect);
    iui_emit_box(ctx, (iui_rect_t) {0, 0, screen_width, screen_height}, 0.f,
                 ctx->colors.scrim);
    iui_draw_shadow(ctx, rect, corner, IUI_ELEVATION_3);
    iui_emit_box(ctx, rect, corner, ctx->colors.surface_container_high);
}

/* Draw a dialog action button (filled primary or text style) with a centered
 * label. Returns the interaction state so callers can apply their own
 * click-through protection before acting on IUI_STATE_PRESSED.
 */
static inline iui_state_t iui_dialog_button(iui_context *ctx,
                                            iui_rect_t rect,
                                            float corner,
                                            const char *label,
                                            bool filled)
{
    iui_state_t state = iui_get_component_state(ctx, rect, false);
    uint32_t fg = filled ? ctx->colors.on_primary : ctx->colors.primary;
    if (filled)
        iui_emit_box(ctx, rect, corner, ctx->colors.primary);
    iui_draw_hover_layer(ctx, rect, corner, fg, state);
    iui_draw_text_centered(ctx, rect, label, fg);
    return state;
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

/* END shared widget helpers */

#endif /* IUI_INTERNAL_H */
