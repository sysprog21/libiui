/*
 * Immediate Mode UI Library
 *
 * Reference: Material Design 3 (MD3)
 *            https://m3.material.io/
 */

#ifndef IUI_H_
#define IUI_H_

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* MD3 component specifications (dimensions, durations, accessibility) */
#include "iui-spec.h"

/* System Configuration - Override before including this header
 *
 * Capacities that are Kconfig symbols (CONFIG_IUI_*, from iui_config.h) take
 * their value from there when the macro is not defined yet. Include
 * iui_config.h before this header, or define the same values with -D: a client
 * built with other values than the library is refused by iui_init() (see
 * IUI_CONFIG_SIGNATURE).
 */
#ifndef IUI_MAX_WINDOWS
#ifdef CONFIG_IUI_MAX_WINDOWS
#define IUI_MAX_WINDOWS CONFIG_IUI_MAX_WINDOWS
#else
#define IUI_MAX_WINDOWS 16
#endif
#endif
#ifndef IUI_STRING_BUFFER_SIZE
#ifdef CONFIG_IUI_STRING_BUFFER_SIZE
#define IUI_STRING_BUFFER_SIZE CONFIG_IUI_STRING_BUFFER_SIZE
#else
#define IUI_STRING_BUFFER_SIZE 2048
#endif
#endif
#ifndef IUI_MAX_LAYOUT_DEPTH
#define IUI_MAX_LAYOUT_DEPTH 8
#endif
#ifndef IUI_MAX_LAYOUT_CHILDREN
#define IUI_MAX_LAYOUT_CHILDREN 16
#endif
#ifndef IUI_MAX_TABLE_COLS
#define IUI_MAX_TABLE_COLS 16
#endif
#ifndef IUI_SEARCH_QUERY_SIZE
#ifdef CONFIG_IUI_SEARCH_QUERY_SIZE
#define IUI_SEARCH_QUERY_SIZE CONFIG_IUI_SEARCH_QUERY_SIZE
#else
#define IUI_SEARCH_QUERY_SIZE 256
#endif
#endif
#ifndef IUI_ID_STACK_SIZE
#define IUI_ID_STACK_SIZE 8
#endif
#ifndef IUI_MAX_INPUT_LAYERS
#ifdef CONFIG_IUI_MAX_INPUT_LAYERS
#define IUI_MAX_INPUT_LAYERS CONFIG_IUI_MAX_INPUT_LAYERS
#else
#define IUI_MAX_INPUT_LAYERS 8
#endif
#endif

/* Surfaces that shield what is drawn under them per frame: every window, and
 * every standard sheet or drawer, takes one
 */
#ifndef IUI_MAX_BLOCKING_REGIONS
#ifdef CONFIG_IUI_MAX_BLOCKING_REGIONS
#define IUI_MAX_BLOCKING_REGIONS CONFIG_IUI_MAX_BLOCKING_REGIONS
#else
#define IUI_MAX_BLOCKING_REGIONS (IUI_MAX_WINDOWS + 16)
#endif
#endif

/* Labeled widgets per frame that Tab can reach; up to 1.5 times as many get
 * distinct IDs when their label repeats in one scope
 */
#ifndef IUI_MAX_FOCUSABLE_WIDGETS
#ifdef CONFIG_IUI_MAX_FOCUSABLE_WIDGETS
#define IUI_MAX_FOCUSABLE_WIDGETS CONFIG_IUI_MAX_FOCUSABLE_WIDGETS
#else
#define IUI_MAX_FOCUSABLE_WIDGETS 256
#endif
#endif
#ifndef IUI_CLIP_STACK_SIZE
#define IUI_CLIP_STACK_SIZE 8
#endif

/* Slots of the per-frame widget ID set, kept at most three quarters full */
#ifndef IUI_FRAME_ID_SLOTS
#ifdef CONFIG_IUI_FRAME_ID_SLOTS
#define IUI_FRAME_ID_SLOTS CONFIG_IUI_FRAME_ID_SLOTS
#else
#define IUI_FRAME_ID_SLOTS (2 * IUI_MAX_FOCUSABLE_WIDGETS)
#endif
#endif

/* Text width cache: entries (0 compiles the cache out) and the longest text,
 * terminator included, that is cached
 */
#ifndef IUI_TEXT_CACHE_SIZE
#ifdef CONFIG_IUI_TEXT_CACHE_SIZE
#define IUI_TEXT_CACHE_SIZE CONFIG_IUI_TEXT_CACHE_SIZE
#else
#define IUI_TEXT_CACHE_SIZE 64
#endif
#endif
#ifndef IUI_TEXT_CACHE_KEY_SIZE
#ifdef CONFIG_IUI_TEXT_CACHE_KEY_SIZE
#define IUI_TEXT_CACHE_KEY_SIZE CONFIG_IUI_TEXT_CACHE_KEY_SIZE
#else
#define IUI_TEXT_CACHE_KEY_SIZE 32
#endif
#endif

/* Hash index slots of the cache: four per entry keeps the probe sequences short
 */
#define IUI_TEXT_CACHE_INDEX_SIZE (4 * (IUI_TEXT_CACHE_SIZE))

/* Damage rectangles the context keeps (CONFIG_FEATURE_DAMAGE). When more are
 * added, the one that grows least takes it, so nothing is lost; a table of 1
 * keeps one bounding rectangle.
 */
#ifndef IUI_MAX_DAMAGE_RECTS
#define IUI_MAX_DAMAGE_RECTS 8
#endif

/* Capacity checks that compile as C99 and C++: a negative array size fails */
#define IUI_CAPACITY_CHECK_(name, cond) \
    typedef char iui_capacity_check_##name[(cond) ? 1 : -1]

/* The index masks with (slots - 1) and stores entry + 1 in a uint8_t */
IUI_CAPACITY_CHECK_(text_cache_size,
                    (IUI_TEXT_CACHE_SIZE) >= 0 &&
                        (IUI_TEXT_CACHE_SIZE) <= 128 &&
                        ((IUI_TEXT_CACHE_SIZE) & ((IUI_TEXT_CACHE_SIZE) -1)) ==
                            0);
/* The key size only matters while the cache exists */
IUI_CAPACITY_CHECK_(text_cache_key,
                    (IUI_TEXT_CACHE_SIZE) == 0 ||
                        (IUI_TEXT_CACHE_KEY_SIZE) >= 2);
IUI_CAPACITY_CHECK_(damage_rects, (IUI_MAX_DAMAGE_RECTS) >= 1);
IUI_CAPACITY_CHECK_(capacities,
                    (IUI_MAX_WINDOWS) >= 1 && (IUI_MAX_WINDOWS) < 0xFFFF &&
                        (IUI_MAX_FOCUSABLE_WIDGETS) >= 1 &&
                        (IUI_MAX_BLOCKING_REGIONS) >= 1 &&
                        (IUI_MAX_INPUT_LAYERS) >= 1 &&
                        (IUI_FRAME_ID_SLOTS) >=
                            2 * (IUI_MAX_FOCUSABLE_WIDGETS) &&
                        (IUI_MAX_BLOCKING_REGIONS) >= (IUI_MAX_WINDOWS) &&
                        (IUI_STRING_BUFFER_SIZE) >= 2 &&
                        (IUI_SEARCH_QUERY_SIZE) >= 2);

/* Public Structures */

/* Mouse button flags for multi-button support */
typedef enum iui_mouse_button {
    IUI_MOUSE_LEFT = 1 << 0,
    IUI_MOUSE_RIGHT = 1 << 1,
    IUI_MOUSE_MIDDLE = 1 << 2,
} iui_mouse_button_t;

typedef enum iui_text_alignment {
    IUI_ALIGN_LEFT,
    IUI_ALIGN_CENTER,
    IUI_ALIGN_RIGHT
} iui_text_alignment_t;

typedef enum iui_window_option {
    IUI_WINDOW_PINNED = 1 << 0,
    IUI_WINDOW_RESIZABLE = 1 << 1,
    IUI_WINDOW_AUTO_WIDTH = 1 << 2,  /* Auto-expand width to fit content */
    IUI_WINDOW_AUTO_HEIGHT = 1 << 3, /* Auto-expand height to fit content */
    IUI_WINDOW_AUTO_SIZE = (1 << 2) | (1 << 3) /* Both width and height */
} iui_window_option_t;

/* MD3 Textfield styles */
typedef enum iui_textfield_style {
    IUI_TEXTFIELD_FILLED,
    IUI_TEXTFIELD_OUTLINED, /* border instead of underline */
} iui_textfield_style_t;

/* TextField icon types for leading/trailing icons
 *
 * Icons are drawn using vector primitives (lines, circles, arcs)
 */
typedef enum iui_textfield_icon {
    IUI_TEXTFIELD_ICON_NONE = 0,       /* no icon */
    IUI_TEXTFIELD_ICON_SEARCH,         /* magnifying glass */
    IUI_TEXTFIELD_ICON_CLEAR,          /* X to clear field */
    IUI_TEXTFIELD_ICON_VISIBILITY,     /* eye (show password) */
    IUI_TEXTFIELD_ICON_VISIBILITY_OFF, /* eye with slash (hide password) */
    IUI_TEXTFIELD_ICON_CHECK,          /* checkmark (validation) */
    IUI_TEXTFIELD_ICON_ERROR,          /* exclamation mark (error state) */
} iui_textfield_icon_t;

/* TextField options for advanced text input configuration */
typedef struct {
    iui_textfield_style_t style;        /* filled or outlined */
    const char *placeholder;            /* placeholder text when empty */
    iui_textfield_icon_t leading_icon;  /* on left side (or 0 for none) */
    iui_textfield_icon_t trailing_icon; /* on right side (or 0 for none) */
    bool password_mode; /* show '*' characters instead of text */
    bool read_only;     /* allow selection but not editing */
    bool disabled;      /* gray out and block all interaction */
    /* Text row below the field, drawn only when one of these is set */
    const char *supporting_text; /* hint below the field, or NULL */
    const char *error_text;      /* replaces the hint and puts the field in the
                                  * error state, or NULL
                                  */
    int counter_max; /* > 0: "n/max" at the right of the row, n counted in code
                      * points; it is display only, and over max it puts the
                      * field in the error state
                      */
} iui_textfield_options;

/* Result of a value widget: a slider, range slider, checkbox, radio button,
 * switch, segmented control, tabs, text field, dropdown or chip. Every member
 * is false on a frame the widget was not used, and always false for a disabled
 * widget. Each widget says when its three members fire.
 */
typedef struct {
    /* The value differs from the one passed in. Reported on each frame it
     * differs, so a drag reports on the frames that move the thumb and not on
     * the frames that hold it still.
     */
    bool changed;

    /* The user finished a change: once when a drag ends (released over the
     * widget or outside it) and when a track click has moved the thumb to its
     * target, and at once for a click or a key press, which is a change in one
     * step.
     */
    bool committed;

    /* The user pressed or clicked the widget, or pressed Enter on it while it
     * had focus, whether or not that changed the value: a press on a slider's
     * thumb or track, a click on the radio button that is already chosen.
     */
    bool activated;
} iui_value_result;

/* Text field editing state, kept by the caller across frames
 *
 * Reference: https://m3.material.io/components/text-fields/guidelines#selection
 *
 * Zero-initialize it; iui_textfield() updates the cursor, selection and scroll
 * offset. Set cursor (and an empty selection) to move the caret.
 *
 * When selection_start != selection_end, text between them is selected.
 * Selection is always normalized: selection_start <= selection_end.
 */
typedef struct {
    size_t cursor; /* current cursor position (insertion point) */
    size_t selection_start, selection_end; /* start/end of selection range */
    float scroll_offset;   /* horizontal scroll for text wider than field */
    float last_click_time; /* timestamp of last click (for double/triple) */
    int last_click_count;  /* 1=single, 2=double, 3=triple click detection */
    size_t last_click_pos; /* cursor position of last click (word anchor) */
    bool is_dragging;      /* true when mouse drag selection is active */

    /* Set by iui_textfield() on every call: an icon of the field was clicked
     * this frame. They are read, never written, by the caller.
     */
    bool leading_icon_clicked, trailing_icon_clicked;
} iui_edit_state;

/* MD3 Slider options for enhanced slider configuration
 *
 * Reference: https://m3.material.io/components/sliders/specs
 */
typedef struct {
    const char *start_text;        /* text label at left side */
    const char *end_text;          /* text label at right side */
    bool show_value_indicator;     /* bubble above thumb during drag */
    const char *value_format;      /* printf format string (NULL = "%.0f") */
    uint32_t active_track_color;   /* 0 = use theme primary */
    uint32_t inactive_track_color; /* 0 = use theme surface_container_highest */
    uint32_t handle_color;         /* 0 = use theme primary */
    bool disabled;                 /* grayed out, no interaction */
    bool show_ticks;               /* a dot at each step (needs step > 0) */
    const char *id;                /* stable name (NULL = by position) */
} iui_slider_options;

/* MD3 Range Slider state for two-thumb interaction
 *
 * Reference: https://m3.material.io/components/sliders/specs
 */
typedef struct {
    float value_low;  /* current low-end value (updated by widget) */
    float value_high; /* current high-end value (updated by widget) */
} iui_range_slider_state;

/* MD3 Card styles */
typedef enum iui_card_style {
    IUI_CARD_ELEVATED, /* shadow effect */
    IUI_CARD_FILLED,   /* surface_container_high */
    IUI_CARD_OUTLINED, /* surface + outline border */
} iui_card_style_t;

/* MD3 Top App Bar sizes
 *
 * Reference: https://m3.material.io/components/top-app-bar/specs
 */
typedef enum iui_appbar_size {
    IUI_APPBAR_SMALL,  /* 64dp fixed height, title_large typography */
    IUI_APPBAR_CENTER, /* 64dp fixed height, centered title */
    IUI_APPBAR_MEDIUM, /* 112dp→64dp, collapses on scroll */
    IUI_APPBAR_LARGE,  /* 152dp→64dp, collapses on scroll */
} iui_appbar_size_t;

/* MD3 Elevation levels for shadow system
 *
 * Elevation creates depth perception through layered shadows
 */
typedef enum iui_elevation {
    IUI_ELEVATION_0 = 0, /* No shadow (flat) */
    IUI_ELEVATION_1 = 1, /* Subtle shadow (cards, chips) */
    IUI_ELEVATION_2 = 2, /* Medium shadow (buttons, FAB) */
    IUI_ELEVATION_3 = 3, /* Pronounced shadow (menus, dialogs) */
    IUI_ELEVATION_4 = 4, /* High shadow (navigation drawers) */
    IUI_ELEVATION_5 = 5, /* Maximum shadow (modals) */
} iui_elevation_t;

/* MD3 Motion System - Easing Types
 *
 * Reference: https://m3.material.io/styles/motion/easing-and-duration
 *
 * Based on cubic-bezier curves from Material Design 3 specification
 */
typedef enum iui_easing {
    IUI_EASING_LINEAR,   /* Linear (no easing) */
    IUI_EASING_STANDARD, /* Standard: balanced enter/exit (0.2, 0.0, 0, 1.0) */
    IUI_EASING_STANDARD_DECELERATE, /* Enter animations (0.0, 0.0, 0, 1.0) */
    IUI_EASING_STANDARD_ACCELERATE, /* Exit animations (0.3, 0.0, 1.0, 1.0) */
    IUI_EASING_EMPHASIZED, /* Emphasized: transitions (0.2, 0.0, 0, 1.0) */
    IUI_EASING_EMPHASIZED_DECELERATE, /* Attention-grab (0.05,0.7,0.1,1.0) */
    IUI_EASING_EMPHASIZED_ACCELERATE, /* Quick dismissals (0.3,0.0,0.8,0.15) */
} iui_easing_t;

/* Motion configuration for asymmetric timing
 *
 * Allows different durations/easings for enter vs exit transitions
 */
typedef struct {
    float enter_duration; /* Duration for enter/show animations (seconds) */
    float exit_duration;  /* Duration for exit/hide animations (seconds) */
    iui_easing_t enter_easing; /* Easing curve for enter animations */
    iui_easing_t exit_easing;  /* Easing curve for exit animations */
} iui_motion_config;

typedef enum iui_key_code {
    IUI_KEY_NONE = 0,
    IUI_KEY_BACKSPACE = 8,
    IUI_KEY_TAB = 9,
    IUI_KEY_ENTER = 13,
    IUI_KEY_ESCAPE = 27,
    IUI_KEY_DELETE = 127,
    IUI_KEY_LEFT = 256,
    IUI_KEY_RIGHT,
    IUI_KEY_UP,
    IUI_KEY_DOWN,
    IUI_KEY_HOME,
    IUI_KEY_END
} iui_key_code_t;

/* Keyboard modifier flags for Ctrl/Shift/Alt combinations */
typedef enum iui_modifier {
    IUI_MOD_NONE = 0,
    IUI_MOD_CTRL = 1 << 0,
    IUI_MOD_SHIFT = 1 << 1,
    IUI_MOD_ALT = 1 << 2,
} iui_modifier_t;

/* Snackbar state structure for timed notification messages */
typedef struct {
    const char *message;      /* message to display */
    const char *action_label; /* optional action button label */
    float duration;           /* display duration in seconds */
    float timer;              /* internal countdown timer */
    bool open;                /* true when snackbar is visible */
} iui_snackbar_state;

/* Scrollable container state (user-provided)
 *
 * Content size is measured automatically during iui_scroll_end()
 */
typedef struct {
    float scroll_x, scroll_y;   /* current scroll offset (pixels) */
    float content_w, content_h; /* measured size (set by iui_scroll_end) */
} iui_scroll_state;

/* Menu item structure for vertical menus */
typedef struct {
    const char *text;          /* menu item label */
    const char *leading_icon;  /* optional icon on left */
    const char *trailing_text; /* optional shortcut text */
    const char *trailing_icon; /* optional icon on right */
    bool is_divider;           /* visual separator line */
    bool is_gap;               /* vertical spacing without line */
    bool disabled;             /* grayed out, no interaction */
} iui_overlay_item_t;

/* Menu options for customization */
typedef struct {
    float min_width; /* minimum menu width (0 = IUI_MENU_MIN_WIDTH, 112) */
    float max_width; /* maximum menu width (0 = IUI_MENU_MAX_WIDTH, 280) */
} iui_menu_options;

/* Menu state structure (user-provided for menu lifecycle) */
typedef struct {
    bool open;           /* true when menu is visible */
    float x, y;          /* menu position */
    float width, height; /* computed menu dimensions */
    /* internal: widest item measured so far this frame; the next frame's width
     * fits it, within the min and max widths
     */
    float content_width;
} iui_menu_state;

/* Dialog state structure for alert/confirmation dialogs
 *
 * Distinct from IUI_OVERLAY_MODAL which allows arbitrary content
 */
typedef struct {
    const char *title;   /* dialog title text */
    const char *message; /* dialog body message */
    const char *buttons; /* semicolon-separated button labels */
    int selected_button; /* 0-N for clicked button, -1 if dismissed */
    bool open;           /* true when dialog is visible */
    int button_count;    /* parsed button count (internal) */
    float scrim;         /* scrim fade progress 0-1 (internal) */
} iui_dialog_state;

/* Date picker state structure for calendar date selection
 *
 * Reference: https://m3.material.io/components/date-pickers
 *
 * Modal calendar picker with month/year navigation
 */
typedef struct {
    int year, month, day;      /* selected date (year/month/day) */
    int view_year, view_month; /* currently viewing year/month (1-12) */
    bool open;                 /* true when picker is visible */
    bool confirmed;            /* true when user confirmed selection */
    float scrim;               /* scrim fade progress 0-1 (internal) */
} iui_date_picker_state;

/* Time picker state structure for clock time selection
 *
 * Reference: https://m3.material.io/components/time-pickers
 *
 * Modal clock dial picker with hour/minute selection
 */
typedef struct {
    int hour, minute;      /* selected time; hour is 0-23 once confirmed */
    bool is_pm;            /* AM/PM indicator (for 12H format) */
    bool use_24h;          /* true for 24H format, false for 12H */
    bool open;             /* true when picker is visible */
    bool confirmed;        /* true when user confirmed selection */
    bool selecting_minute; /* true when selecting minute */
    float scrim;           /* scrim fade progress 0-1 (internal) */
} iui_time_picker_state;

/* Full-screen dialog state for immersive tasks
 *
 * Reference: https://m3.material.io/components/dialogs
 *
 * Full-screen modal with app bar header and content area
 */
typedef struct {
    const char *title; /* dialog title in header */
    bool open;         /* true when dialog is visible */
    int action_count;  /* number of actions added this frame */
    float action_x;    /* next action button x position (internal) */
} iui_fullscreen_dialog_state;

/* Search view state for full-screen search experience
 *
 * Reference: https://m3.material.io/components/search
 *
 * Modal search with suggestions list
 */
typedef struct {
    char query[IUI_SEARCH_QUERY_SIZE]; /* current search query text */
    size_t cursor;                     /* cursor position in query */
    bool open;                         /* true when search view is visible */
    float suggestion_y; /* next suggestion y position (internal) */
    float width;        /* view (screen) width (internal) */
    int clip_depth;     /* clip depth at the end of begin (internal) */
} iui_search_view_state;

/* Dropdown menu options for configuration */
typedef struct {
    const char *const *options; /* array of option strings */
    int option_count;           /* number of options */
    int *selected_index;        /* pointer to selected option index */
    const char *label;          /* floating label text */
    const char *helper_text;    /* helper text below field */
    bool disabled;              /* grayed out, no interaction */
} iui_dropdown_options;

/* MD3 List types
 *
 * Reference: https://m3.material.io/components/lists
 */
typedef enum iui_list_type {
    IUI_LIST_ONE_LINE,   /* 56dp: headline only */
    IUI_LIST_TWO_LINE,   /* 72dp: headline + supporting text */
    IUI_LIST_THREE_LINE, /* 88dp: headline + 2-line supporting text */
} iui_list_type_t;

/* MD3 List leading element types */
typedef enum iui_list_leading {
    IUI_LIST_LEADING_NONE,     /* no leading element */
    IUI_LIST_LEADING_ICON,     /* 24dp icon */
    IUI_LIST_LEADING_AVATAR,   /* 40dp circular avatar */
    IUI_LIST_LEADING_IMAGE,    /* 56dp square image */
    IUI_LIST_LEADING_CHECKBOX, /* checkbox control */
    IUI_LIST_LEADING_RADIO,    /* radio button control */
} iui_list_leading_t;

/* MD3 List trailing element types */
typedef enum iui_list_trailing {
    IUI_LIST_TRAILING_NONE,     /* no trailing element */
    IUI_LIST_TRAILING_ICON,     /* 24dp icon */
    IUI_LIST_TRAILING_TEXT,     /* supporting text (meta) */
    IUI_LIST_TRAILING_CHECKBOX, /* checkbox control */
    IUI_LIST_TRAILING_SWITCH,   /* switch toggle */
} iui_list_trailing_t;

/* List item configuration, passed to iui_list_item() */
typedef struct {
    iui_list_type_t type;      /* line count (zero = IUI_LIST_ONE_LINE) */
    const char *headline;      /* primary text (required) */
    const char *supporting;    /* secondary text (optional, for 2/3 line) */
    const char *overline;      /* overline text above headline (optional) */
    const char *leading_icon;  /* icon name (see iui_draw_icon) for ICON */
    const char *trailing_icon; /* icon name (see iui_draw_icon) for ICON */
    const char *trailing_text; /* meta text for trailing_text type */
    iui_list_leading_t leading_type;   /* leading element type */
    iui_list_trailing_t trailing_type; /* trailing element type */
    bool *checkbox_value;              /* pointer for checkbox/switch state */
    int *radio_value;                  /* pointer for radio group value */
    int radio_option;                  /* this item's radio option value */
    bool disabled;                     /* grayed out, no interaction */
    bool show_divider;                 /* draw divider below this item */
} iui_list_item_options;

/* MD3 Navigation Rail state
 *
 * Reference: https://m3.material.io/components/navigation-rail
 */
typedef struct {
    float x, y;     /* rail position */
    float height;   /* rail height */
    bool expanded;  /* true = wide rail with labels beside icons; set by app */
    int item_count; /* number of items added */
    int selected;   /* currently selected item index */
    bool clipped;   /* internal: begin pushed a clip rect */
} iui_nav_rail_state;

/* MD3 Navigation Bar state
 *
 * Reference: https://m3.material.io/components/navigation-bar
 */
typedef struct {
    float x, y;      /* bar position */
    float width;     /* bar width */
    int item_count;  /* number of items added so far */
    int total_items; /* expected total items (for width calculation) */
    int selected;    /* currently selected item index */
    bool clipped;    /* internal: begin pushed a clip rect */
} iui_nav_bar_state;

/* MD3 Navigation Drawer state
 *
 * Reference: https://m3.material.io/components/navigation-drawer
 */
typedef struct {
    bool open;           /* drawer visibility */
    bool modal;          /* true = modal with scrim, false = standard */
    float x, y;          /* drawer position */
    float height;        /* drawer height */
    float content_h;     /* internal: height of items and dividers so far */
    int selected;        /* currently selected item index */
    float anim_progress; /* 0.0 = closed, 1.0 = fully open */
    int layer_id;        /* internal: input layer ID of a standard drawer */
    bool clipped;        /* internal: begin pushed a clip rect */
} iui_nav_drawer_state;

/* MD3 Side Sheet state */
typedef struct {
    bool open;
    bool modal;
    float x, y;          /* side sheet position */
    float width;         /* current or target width */
    float height;        /* side sheet height */
    float anim_progress; /* 0.0 = closed, 1.0 = fully open */
    float saved_layout_x, saved_layout_y;
    float saved_layout_w, saved_layout_h;
    int layer_id; /* internal: input layer ID of a standard sheet */
    bool clipped; /* internal: begin pushed a clip rect */
} iui_side_sheet_state;

/* MD3 Carousel State */
typedef struct {
    iui_scroll_state scroll;
    int item_count;
    float item_width;
    float item_height;
} iui_carousel_state;

/* MD3 Button styles */
typedef enum iui_button_style {
    IUI_BUTTON_TONAL,    /* current default (surface_container bg) */
    IUI_BUTTON_FILLED,   /* primary bg, on_primary text */
    IUI_BUTTON_OUTLINED, /* transparent + outline border */
    IUI_BUTTON_TEXT,     /* no background, just text */
    IUI_BUTTON_ELEVATED, /* surface_container_high + shadow */
} iui_button_style_t;

/* MD3 Typography Scale */
typedef struct {
    float display_large;   /* 57px (not commonly used in immediate mode) */
    float display_medium;  /* 45px (not commonly used in immediate mode) */
    float display_small;   /* 36px (not commonly used in immediate mode) */
    float headline_large;  /* 32px (not commonly used in immediate mode) */
    float headline_medium; /* 28px (not commonly used in immediate mode) */
    float headline_small;  /* 24px */
    float title_large;     /* 22px */
    float title_medium;    /* 16px */
    float title_small;     /* 14px */
    float body_large;      /* 16px (was body1 in previous MD spec) */
    float body_medium;     /* 14px (was body2 in previous MD spec) */
    float body_small;      /* 12px (was caption in previous MD spec) */
    float label_large;     /* 14px (used for buttons, chips) */
    float label_medium;    /* 12px (used for secondary buttons, chips) */
    float label_small;     /* 11px (used for overlines, helper text) */
} iui_typography_scale;

/* MD3 Shape Tokens */
typedef struct {
    float none;        /* 0dp */
    float extra_small; /* 2dp */
    float small;       /* 4dp */
    float medium;      /* 8dp */
    float large;       /* 12dp */
    float extra_large; /* 16dp */
    float full;        /* height/2 (pill shape) */
} iui_shape_tokens;

/* MD3 Spacing Tokens
 *
 * Reference: https://m3.material.io/foundations/layout/applying-layout
 *
 * All spacing values follow the 4dp grid system
 */
typedef struct {
    float none; /* 0dp */
    float xxs;  /* 4dp  (micro gaps, icon padding) */
    float xs;   /* 8dp  (standard component gaps) */
    float sm;   /* 12dp (menu padding, content spacing) */
    float md;   /* 16dp (container padding, FAB gaps) */
    float lg;   /* 24dp (dialog padding, section spacing) */
    float xl;   /* 32dp (large section margins) */
    float xxl;  /* 48dp (touch targets, major sections) */
} iui_spacing_tokens;

/* Snap value to nearest 4dp grid position
 *
 * Returns the nearest multiple of 4 to maintain MD3 spacing consistency
 */
float iui_spacing_snap(float value);

typedef struct {
    float x, y;
    float width, height;
} iui_rect_t;

/* MD3 Window Size Class for adaptive layouts
 *
 * Reference: https://m3.material.io/foundations/layout/applying-layout
 */
typedef enum iui_size_class {
    IUI_SIZE_CLASS_COMPACT = 0, /* < 600dp: phone portrait */
    IUI_SIZE_CLASS_MEDIUM,      /* 600-839dp: tablet portrait, foldable */
    IUI_SIZE_CLASS_EXPANDED,    /* 840-1199dp: tablet landscape */
    IUI_SIZE_CLASS_LARGE,       /* 1200-1599dp: desktop */
    IUI_SIZE_CLASS_XLARGE,      /* >= 1600dp: large desktop */
} iui_size_class_t;

/* Sizing modes for box children */
typedef enum iui_sizing_type {
    IUI_SIZE_GROW = 0, /* expand to fill (default when zero-initialized) */
    IUI_SIZE_FIXED,    /* exact pixels */
    IUI_SIZE_PERCENT,  /* fraction of parent (0.0-1.0) */
} iui_sizing_type_t;

typedef struct {
    iui_sizing_type_t type;
    float value; /* pixels, weight, or fraction */
    float min;   /* 0 = unconstrained */
    float max;   /* 0 = unconstrained */
} iui_sizing_t;

#define IUI_FIXED(px) ((iui_sizing_t) {IUI_SIZE_FIXED, (px), 0, 0})
#define IUI_GROW(w) ((iui_sizing_t) {IUI_SIZE_GROW, (w), 0, 0})
#define IUI_PERCENT(f) ((iui_sizing_t) {IUI_SIZE_PERCENT, (f), 0, 0})

/* Box container direction and alignment */
typedef enum iui_direction { IUI_DIR_ROW = 0, IUI_DIR_COLUMN } iui_direction_t;
typedef enum iui_cross_align {
    IUI_CROSS_STRETCH = 0,
    IUI_CROSS_START,
    IUI_CROSS_CENTER,
    IUI_CROSS_END
} iui_cross_align_t;
typedef struct {
    float left, right, top, bottom;
} iui_padding_t;

#define IUI_PAD_ALL(v) ((iui_padding_t) {(v), (v), (v), (v)})

/* Table layout state, kept by the caller across frames; see iui_layout_begin().
 * Every field is managed by the library, so treat them as read-only.
 */
typedef struct {
    int cols;                         /* number of columns */
    float widths[IUI_MAX_TABLE_COLS]; /* computed column widths */
    float start_x;                    /* table start x position */
    float current_x;                  /* current cell x position */
    float row_y;                      /* current row y position */
    int current_col;                  /* current column index */
    int row_index;                    /* current data row index */
    bool in_header;                   /* the next cells fill the header row */
} iui_table_state;

/* What iui_layout_begin() opens */
typedef enum iui_layout_kind {
    IUI_LAYOUT_BOX = 0, /* flexbox-like row or column (default) */
    IUI_LAYOUT_GRID,    /* equal cells filled left to right */
    IUI_LAYOUT_TABLE,   /* columns of text cells in rows */
} iui_layout_kind_t;

/* Layout options: set the members of the chosen @kind, leave the rest zero */
typedef struct {
    iui_layout_kind_t kind;

    /* IUI_LAYOUT_BOX */
    iui_direction_t direction; /* ROW (default) or COLUMN */
    int child_count;           /* number of children */
    const iui_sizing_t *sizes; /* main-axis sizes (NULL = all GROW(1)) */
    float cross;               /* cross-axis size (0 = fill parent) */
    float gap;                 /* spacing between children (snapped to 4dp) */
    iui_padding_t padding;     /* inner padding (snapped to 4dp) */
    iui_cross_align_t align;   /* cross-axis child alignment */

    /* IUI_LAYOUT_GRID and IUI_LAYOUT_TABLE */
    int cols; /* number of columns */

    /* IUI_LAYOUT_GRID */
    float cell_w, cell_h; /* size of each cell */
    float pad;            /* padding between cells */

    /* IUI_LAYOUT_TABLE */
    iui_table_state *table; /* state the caller keeps (may be a local) */
    const float *widths; /* per column: positive fixed, negative flex ratio */
    bool header;         /* the first row of cells is the header */
} iui_layout_opts_t;

/* Renderer callbacks.
 *
 * Contract: iui_init() accepts a renderer that has draw_box and set_clip_rect
 * and a way to draw text, and refuses any other (IUI_INIT_ERR_RENDERER):
 *
 * - required: draw_box and set_clip_rect. The library paints in call order,
 *   clipped by the latest set_clip_rect.
 * - text, one of: draw_text and text_width together (raster text), or
 *   config.vector with all four path callbacks (the built-in vector font). A
 *   vector with a callback missing is refused even next to a raster pair.
 *   With both, the raster pair draws the text, unless iui_set_renderer_ext()
 *   asks for the vector font. A raster callback without the other is no text:
 *   next to a complete vector it is dropped, on its own it is refused.
 * - optional: draw_line, draw_circle and draw_arc. Each one missing, the
 *   shapes it draws fall back to boxes: a disc is one draw_box with a corner
 *   radius (a renderer that ignores the radius draws a square), a ring, an arc
 *   and a diagonal line are runs of small squares (at most 49), so they look
 *   coarser than the primitive. This covers icons, outlined shapes, the list
 *   avatar, radio and switch, the time picker's dial hand and the circular
 *   progress indicator. A renderer that has the primitive is never given the
 *   boxes.
 *
 * Color contract: every uint32_t color is 0xAARRGGBB with straight
 * (non-premultiplied) alpha, so 0x80ff0000 is red at half opacity. The
 * destination surface is not required to be opaque: a renderer composites
 * source-over, ao = sa + da * (1 - sa) and co = (cs * sa + cd * da * (1 - sa))
 * / ao, with co = 0 when ao = 0. A renderer with an opaque target may skip the
 * destination alpha, which reduces to co = cs * sa + cd * (1 - sa). The bundled
 * software port (ports/port-sw.h) does both and matches the formula within 1
 * LSB per channel.
 */
typedef struct {
    void (*draw_box)(iui_rect_t rect,
                     float radius,
                     uint32_t srgb_color,
                     void *user);
    void (*draw_text)(float x,
                      float y,
                      const char *text,
                      uint32_t srgb_color,
                      void *user); /* draw a text top-left aligned with x, y */
    void (*set_clip_rect)(uint16_t min_x,
                          uint16_t min_y,
                          uint16_t max_x,
                          uint16_t max_y,
                          void *user);
    float (*text_width)(const char *text, void *user);

    /* Vector primitives (optional, NULL = not supported)
     *
     * Enables gauges, charts, progress indicators, and custom rendering
     */
    void (*draw_line)(float x0,
                      float y0,
                      float x1,
                      float y1,
                      float width,
                      uint32_t srgb_color,
                      void *user);
    void (*draw_circle)(float cx,
                        float cy,
                        float radius,
                        uint32_t fill_color,   /* 0 = no fill */
                        uint32_t stroke_color, /* 0 = no stroke */
                        float stroke_width,
                        void *user);
    void (*draw_arc)(float cx,
                     float cy,
                     float radius,
                     float start_angle, /* radians, 0 = right, PI/2 = down */
                     float end_angle,   /* radians */
                     float width,
                     uint32_t srgb_color,
                     void *user);
    void *user;
} iui_renderer_t;

/* Vector font callbacks for path-based text rendering
 *
 * Glyph bytecode format (1/64 unit coords):
 * - Header [6 bytes]: left_bearing, right_bearing, ascent, descent, n_snap_x,
 *   n_snap_y
 * - Snap arrays: snap_x[n_snap_x], snap_y[n_snap_y]
 * - Opcodes: 'm' x y (move), 'l' x y (line), 'c' x1 y1 x2 y2 x3 y3 (cubic),
 *   'e' (end)
 */
typedef struct {
    void (*path_move)(float x, float y, void *user);
    void (*path_line)(float x, float y, void *user);
    void (*path_curve)(float x1,
                       float y1,
                       float x2,
                       float y2,
                       float x3,
                       float y3,
                       void *user);
    void (*path_stroke)(float width, uint32_t color, void *user);

    /* Optional: report a path overflow to the core.
     *
     * Return true, and clear the flag, if path_move/path_line/path_curve
     * dropped a point (the port's path buffer, IUI_PORT_MAX_PATH_POINTS, was
     * full) since the last call. The core calls it after every path_stroke; a
     * true result sets IUI_DETAIL_PATH_POINTS (see iui_get_status()). NULL =
     * never reports.
     */
    bool (*path_overflowed)(void *user);

    /* Optional: fill the path built by path_move/path_line/path_curve with
     * @color, closed by a line from its last point to its first, and clear it
     * (as path_stroke does). The path is one contour; the fill has the same
     * anti-aliased edge as a stroke. NULL = the port cannot fill a path. A
     * command recorder only records fills for a port that has one, and the
     * stream it makes must not be replayed to a target without one.
     */
    void (*path_fill)(uint32_t color, void *user);
} iui_vector_t;

typedef struct {
    void *buffer;            /* malloc-aligned storage */
    size_t buffer_size;      /* at least iui_min_memory_size() bytes */
    iui_renderer_t renderer; /* draw_box and set_clip_rect required */
    float font_height;       /* logical font height in pixels */
    /* Text backend when there is no raster pair (renderer contract above) */
    const iui_vector_t *vector;

    /* Screen size in pixels, for damage tracking only (iui_damage_add()); 0
     * leaves damage tracking off
     */
    float screen_w, screen_h;
} iui_config_t;

typedef struct iui_context iui_context;

/* Renderer extension: renderer properties that iui_config_t cannot carry
 * without a size field. The structure only grows at its end, so an application
 * built against an older header stays valid:
 *
 * - @size is the size of the structure the application filled in, normally
 *   sizeof(iui_renderer_ext_t). The library reads min(@size, sizeof) bytes and
 *   takes every field that @size does not cover whole as zero. A @size below
 *   the header (the @size and @version fields) is refused.
 * - @version is the layout version the application was built with. A version
 *   above IUI_RENDERER_EXT_VERSION is accepted: only the known fields are read.
 * - @overflowed (version 2) is the drop report of a buffering renderer, see
 *   the field.
 * - @draw_text_vec (version 3) takes over vector text, see the field.
 * - @caps are IUI_RENDERER_CAP_* bits. By default the library infers what the
 *   renderer supports from its callbacks; a capability bit that is set
 *   overrides that inference, a bit that is clear leaves it alone. Bits the
 *   library does not know are ignored.
 */
typedef struct iui_renderer_ext {
    uint32_t size;
    uint32_t version;
    uint64_t caps;

    /* Optional: report dropped draw work. A renderer that buffers its commands
     * in fixed storage returns true, and clears its flag, if it had to drop a
     * command since the last call. The core calls it at the end of every frame,
     * with the renderer's @user; a true result sets IUI_DETAIL_COMMAND_BUFFER
     * (see iui_get_status()). NULL = never reports.
     */
    bool (*overflowed)(void *user);

    /* Optional: draw text in the built-in vector font (iui_config_t.vector) as
     * a whole string, in place of the glyph path callbacks. The core calls it
     * for every vector text, with the origin (@x, @y) of the text box as
     * draw_text takes it, the effective @font_height (typography styles change
     * it between calls), the @ascent of the built-in font in its glyph units,
     * and the text's @color. The callback draws nothing itself: a renderer that
     * records calls keeps the string, and can draw it later, with the same
     * strokes the core would have made, through a glyph emitter of its own
     * (ports/port-cmd.h does). NULL = the core emits glyph paths as before.
     */
    void (*draw_text_vec)(float x,
                          float y,
                          const char *text,
                          float font_height,
                          int ascent,
                          uint32_t color,
                          void *user);
} iui_renderer_ext_t;

#define IUI_RENDERER_EXT_VERSION 3u

/* Measure and draw text with the vector font of iui_config_t.vector even though
 * the renderer has raster text callbacks. Without iui_config_t.vector the bit
 * has no effect. Inference: raster text callbacks win when both exist.
 */
#define IUI_RENDERER_CAP_VECTOR_TEXT (UINT64_C(1) << 0)

/* Error reporting (see docs/capacity.md)
 *
 * A fixed table that fills up, or a call that breaks the begin/end pairing
 * rules, never corrupts state: the call does nothing and the context records
 * why. The first error of a frame is kept and later ones are dropped; the
 * status is cleared by iui_begin_frame() and stays readable after
 * iui_end_frame(). Normal cache eviction (the text cache) is not an error.
 */
typedef enum iui_status {
    IUI_OK = 0,
    IUI_ERR_CAPACITY, /* a fixed capacity was full: work was dropped */
    IUI_ERR_MISUSE,   /* the call sequence broke a rule: the call did nothing */
} iui_status;

/* What overflowed (IUI_ERR_CAPACITY) or what broke a rule (IUI_ERR_MISUSE) */
typedef enum iui_status_detail {
    IUI_DETAIL_NONE = 0,
    /* IUI_ERR_CAPACITY */
    IUI_DETAIL_WINDOWS,           /* IUI_MAX_WINDOWS */
    IUI_DETAIL_LAYOUT_DEPTH,      /* IUI_MAX_LAYOUT_DEPTH */
    IUI_DETAIL_LAYOUT_CHILDREN,   /* IUI_MAX_LAYOUT_CHILDREN */
    IUI_DETAIL_TABLE_COLS,        /* IUI_MAX_TABLE_COLS */
    IUI_DETAIL_INPUT_LAYERS,      /* IUI_MAX_INPUT_LAYERS */
    IUI_DETAIL_BLOCKING_REGIONS,  /* IUI_MAX_BLOCKING_REGIONS */
    IUI_DETAIL_FOCUSABLE_WIDGETS, /* IUI_MAX_FOCUSABLE_WIDGETS */
    IUI_DETAIL_FRAME_IDS,         /* widget ID set (3/4 of 2x focusable) */
    IUI_DETAIL_CLIP_STACK,        /* IUI_CLIP_STACK_SIZE */
    IUI_DETAIL_ID_STACK,          /* IUI_ID_STACK_SIZE */
    IUI_DETAIL_MODAL_DEPTH,       /* open modal owners */
    IUI_DETAIL_STRING_BUFFER,     /* IUI_STRING_BUFFER_SIZE truncated a text */
    IUI_DETAIL_PATH_POINTS,       /* IUI_PORT_MAX_PATH_POINTS (port path) */
    IUI_DETAIL_APPBAR_ACTIONS,    /* IUI_APPBAR_MAX_ACTIONS */
    IUI_DETAIL_DIALOG_ACTIONS,    /* IUI_FULLSCREEN_DIALOG_MAX_ACTIONS */
    IUI_DETAIL_SEGMENTS,          /* IUI_SEGMENTED_MAX_SEGMENTS */
    IUI_DETAIL_DIALOG_LABEL,      /* dialog button label cut to its buffer */
    /* IUI_ERR_MISUSE */
    IUI_DETAIL_NESTED_SCROLL,     /* iui_scroll_begin inside a scroll region */
    IUI_DETAIL_SCROLL_WIDTH,      /* scroll view_w wider than the layout */
    IUI_DETAIL_GRID_WIDTH,        /* grid wider than the window */
    IUI_DETAIL_UNBALANCED_SCROLL, /* window ended inside a scroll region */
    IUI_DETAIL_UNBALANCED_CLIP, /* clip pushes and pops differ at a scope end */
    IUI_DETAIL_UNBALANCED_LAYER, /* input layer leaked at window/frame end */
    /* IUI_ERR_CAPACITY, added after the values above were assigned */
    IUI_DETAIL_COMMAND_BUFFER, /* renderer dropped a command (ext) */
    /* IUI_ERR_MISUSE, added after the values above were assigned */
    IUI_DETAIL_NESTED_LAYOUT, /* a grid or table begun inside a grid or table */
} iui_status_detail_t;

/* Component state enum for standardized widget interaction
 *
 * Provides consistent state handling across all widgets following MD3 patterns
 */
typedef enum iui_state {
    IUI_STATE_DEFAULT,
    IUI_STATE_HOVERED,
    IUI_STATE_PRESSED,
    IUI_STATE_FOCUSED,
    IUI_STATE_DRAGGED,
    IUI_STATE_DISABLED,
} iui_state_t;

/* Theme structure for customizing UI colors (Material Design 3)
 *
 * All colors are in ARGB format (0xAARRGGBB)
 */
typedef struct {
    /* Primary color group (4) */
    uint32_t primary;    /* Key color for prominent components (FAB, buttons) */
    uint32_t on_primary; /* Content color on primary */
    uint32_t primary_container;    /* Standout fill for key components */
    uint32_t on_primary_container; /* Content color on primary_container */

    /* Secondary color group (4) */
    uint32_t secondary;    /* Accent color for less prominent components */
    uint32_t on_secondary; /* Content color on secondary */
    uint32_t secondary_container;    /* Container for secondary accent */
    uint32_t on_secondary_container; /* Content on secondary container */

    /* Tertiary color group (4) */
    uint32_t tertiary;              /* Third accent for contrast/balance */
    uint32_t on_tertiary;           /* Content color on tertiary */
    uint32_t tertiary_container;    /* Container for tertiary accent */
    uint32_t on_tertiary_container; /* Content on tertiary container */

    /* Surface color group (7) */
    uint32_t surface;         /* Default background (cards, sheets, dialogs) */
    uint32_t on_surface;      /* Text and icons on surface */
    uint32_t surface_variant; /* Alternative surface for visual distinction */
    uint32_t on_surface_variant;        /* Content on surface variant */
    uint32_t surface_container_lowest;  /* Lowest elevation surface container */
    uint32_t surface_container_low;     /* Low elevation surface container */
    uint32_t surface_container;         /* Default surface container */
    uint32_t surface_container_high;    /* High elevation surface container */
    uint32_t surface_container_highest; /* Highest */

    /* Outline group (2) */
    uint32_t outline;         /* Subtle borders and dividers */
    uint32_t outline_variant; /* Lower emphasis borders */

    /* Error color group (4) */
    uint32_t error;              /* Error states */
    uint32_t on_error;           /* Content color on error */
    uint32_t error_container;    /* Container for error states */
    uint32_t on_error_container; /* Content on error container */

    /* Utility colors (5) */
    uint32_t shadow;             /* Shadow color for elevation */
    uint32_t scrim;              /* Overlay for modals and dialogs */
    uint32_t inverse_surface;    /* Inverted surface for snackbars, tooltips */
    uint32_t inverse_on_surface; /* Content on inverse surface */
    uint32_t inverse_primary;    /* Primary color for inverse surfaces */

    /* Focus (1). 0 keeps the MD3 focus ring. A color adds a two-pixel outline
     * just inside the focused widget, over its fill, for high contrast. Pick
     * one with a contrast ratio of 3:1 or more against the surface and against
     * the fills of the widgets that take focus (iui_contrast_ratio() checks):
     * on_surface has it against the surface and the containers but not against
     * a primary fill (1.3:1 dark, 2.7:1 light), where on_primary has it. The
     * MD3 ring is clear of the widget and has 3:1 against what is behind it, so
     * a primary-filled widget keeps a visible indicator either way.
     */
    uint32_t focus_ring;
} iui_theme_t;

/* API */

#ifdef __cplusplus
extern "C" {
#endif

/* Returns the number of bytes needed to allocate a iui_context and its buffer
 */
size_t iui_min_memory_size(void);

/* Initializes the library
 * @config: configuration containing all required parameters
 *
 * Returns pointer to the initialized context
 */
iui_context *(iui_init) (const iui_config_t *config);

/* Result of an iui_init() call */
typedef enum {
    IUI_INIT_OK = 0,
    IUI_INIT_ERR_CONFIG,   /* NULL/undersized buffer, bad font height, ... */
    IUI_INIT_ERR_MISMATCH, /* client and library capacities differ */
    /* The renderer cannot draw the library's output (see the renderer contract
     * above iui_renderer_t)
     */
    IUI_INIT_ERR_RENDERER,
} iui_init_result_t;

/* Fold the layout-affecting capacities into one 32-bit value: each is scaled by
 * its own odd constant and the terms are summed, so two values that differ in
 * any one argument, or swapped, differ. Arguments: windows, string buffer, box
 * depth, box children, table columns, search query, ID stack, clip stack, input
 * layers, blocking regions, focusable widgets, frame ID slots, text cache
 * entries, text cache key, the folded sizes of the caller-owned structs
 * (IUI_STATE_SIGNATURE_OF), and the size of iui_config_t.
 */
#define IUI_CONFIG_TERM_(v, k) ((uint32_t) (v) * k##u)
#define IUI_CONFIG_SIGNATURE_OF(w, sb, bd, bc, tc, sq, is, cs, il, br, fw, fs, \
                                ce, ck, ps, cf)                                \
    (2166136261u + IUI_CONFIG_TERM_(w, 2654435761) +                           \
     IUI_CONFIG_TERM_(sb, 2246822519) + IUI_CONFIG_TERM_(bd, 3266489917) +     \
     IUI_CONFIG_TERM_(bc, 668265263) + IUI_CONFIG_TERM_(tc, 374761393) +       \
     IUI_CONFIG_TERM_(sq, 2654435769) + IUI_CONFIG_TERM_(is, 1597334677) +     \
     IUI_CONFIG_TERM_(cs, 3812015801) + IUI_CONFIG_TERM_(il, 2869860233) +     \
     IUI_CONFIG_TERM_(br, 1103515245) + IUI_CONFIG_TERM_(fw, 2891336453) +     \
     IUI_CONFIG_TERM_(fs, 1540483477) + IUI_CONFIG_TERM_(ce, 3432918353) +     \
     IUI_CONFIG_TERM_(ck, 461845907) + (ps) +                                  \
     IUI_CONFIG_TERM_(cf, 2246822507))

/* Fold the sizes of the caller-owned structs the library reads or writes (every
 * iui_*_state, the memory statistics and the theme) the same way: one argument
 * per struct, in the order of IUI_STATE_SIGNATURE. A new state struct is added
 * to both (scripts/check-signature.py fails when it is not).
 */
#define IUI_STATE_SIGNATURE_OF(ed, rs, sn, sc, me, di, dp, tp, fd, sv, nr, nb, \
                               nd, ss, ca, ta, bs, ba, tb, ms, th)             \
    (0u + IUI_CONFIG_TERM_(ed, 1165999195) + IUI_CONFIG_TERM_(rs, 318491983) + \
     IUI_CONFIG_TERM_(sn, 2507474465) + IUI_CONFIG_TERM_(sc, 3429495397) +     \
     IUI_CONFIG_TERM_(me, 423812103) + IUI_CONFIG_TERM_(di, 947094915) +       \
     IUI_CONFIG_TERM_(dp, 4189800043) + IUI_CONFIG_TERM_(tp, 1294717809) +     \
     IUI_CONFIG_TERM_(fd, 340937341) + IUI_CONFIG_TERM_(sv, 504436225) +       \
     IUI_CONFIG_TERM_(nr, 4045821681) + IUI_CONFIG_TERM_(nb, 3725344521) +     \
     IUI_CONFIG_TERM_(nd, 3194814293) + IUI_CONFIG_TERM_(ss, 900862315) +      \
     IUI_CONFIG_TERM_(ca, 3950692953) + IUI_CONFIG_TERM_(ta, 3252481089) +     \
     IUI_CONFIG_TERM_(bs, 1845944877) + IUI_CONFIG_TERM_(ba, 1298004339) +     \
     IUI_CONFIG_TERM_(tb, 771504269) + IUI_CONFIG_TERM_(ms, 2418263129) +      \
     IUI_CONFIG_TERM_(th, 1377446147))

#define IUI_STATE_SIGNATURE                                                 \
    IUI_STATE_SIGNATURE_OF(                                                 \
        sizeof(iui_edit_state), sizeof(iui_range_slider_state),             \
        sizeof(iui_snackbar_state), sizeof(iui_scroll_state),               \
        sizeof(iui_menu_state), sizeof(iui_dialog_state),                   \
        sizeof(iui_date_picker_state), sizeof(iui_time_picker_state),       \
        sizeof(iui_fullscreen_dialog_state), sizeof(iui_search_view_state), \
        sizeof(iui_nav_rail_state), sizeof(iui_nav_bar_state),              \
        sizeof(iui_nav_drawer_state), sizeof(iui_side_sheet_state),         \
        sizeof(iui_carousel_state), sizeof(iui_table_state),                \
        sizeof(iui_bottom_sheet_state), sizeof(iui_bottom_app_bar_state),   \
        sizeof(iui_toolbar_state), sizeof(iui_memory_stats_t),              \
        sizeof(iui_theme_t))

/* The signature of this header's capacities. The library compiles in its own;
 * iui_init() compares the two.
 */
#define IUI_CONFIG_SIGNATURE                                                \
    IUI_CONFIG_SIGNATURE_OF(                                                \
        IUI_MAX_WINDOWS, IUI_STRING_BUFFER_SIZE, IUI_MAX_LAYOUT_DEPTH,      \
        IUI_MAX_LAYOUT_CHILDREN, IUI_MAX_TABLE_COLS, IUI_SEARCH_QUERY_SIZE, \
        IUI_ID_STACK_SIZE, IUI_CLIP_STACK_SIZE, IUI_MAX_INPUT_LAYERS,       \
        IUI_MAX_BLOCKING_REGIONS, IUI_MAX_FOCUSABLE_WIDGETS,                \
        IUI_FRAME_ID_SLOTS, IUI_TEXT_CACHE_SIZE,                            \
        (IUI_TEXT_CACHE_SIZE) ? (IUI_TEXT_CACHE_KEY_SIZE) : 0,              \
        IUI_STATE_SIGNATURE, sizeof(iui_config_t))

/* Initialize with a capacity check: returns NULL, and iui_init_result() reports
 * IUI_INIT_ERR_MISMATCH, when @signature differs from the library's own.
 */
iui_context *iui_init_checked(const iui_config_t *config, uint32_t signature);

/* Result of the latest iui_init() or iui_init_checked() call of the calling
 * thread (a NULL return has no context to keep it in)
 */
iui_init_result_t iui_init_result(void);

/* Memory statistics (see docs/capacity.md)
 *
 * Every byte of the context belongs to exactly one category, so the categories
 * sum to iui_min_memory_size(). A mark is the highest fill a fixed table
 * reached since the context was created or the marks were last reset, next to
 * the table's capacity.
 */
typedef struct {
    uint32_t peak;     /* highest number of entries in use at once */
    uint32_t capacity; /* entries the table holds */
} iui_memory_mark_t;

typedef struct {
    /* Context bytes by category */
    size_t core;       /* rendering, input, layout and widget state, padding */
    size_t text_cache; /* text width cache (0 when compiled out) */
    size_t focus_tables; /* focus order, keys, window tags, frame ID set */
    size_t layer_stacks; /* clip, ID, box, input layer and modal stacks */
    size_t windows;      /* window table and the full-screen surface */
    size_t other;        /* string buffer, field tracking, validation state */

    /* Fixed tables */
    iui_memory_mark_t windows_used, box_depth, focus_widgets, frame_ids,
        clip_depth, id_depth, input_layers, blocking_regions, modal_depth,
        text_cache_entries;
} iui_memory_stats_t;

/* Apply a renderer extension (see iui_renderer_ext_t) to a context
 * @ext: the extension; the library copies what it reads and keeps no pointer,
 *      so it may be a temporary. NULL restores the defaults: every capability
 *      is inferred from the callbacks again.
 *
 * Each call replaces the capabilities of the previous one.
 *
 * Returns false, and changes nothing, for a NULL @ctx or an @ext whose size is
 * below the header.
 */
bool iui_set_renderer_ext(iui_context *ctx, const iui_renderer_ext_t *ext);

/* iui_init(config) is iui_init_checked() with this header's signature, so a
 * client built with other capacities than the library fails cleanly. The
 * function itself stays exported and does not check: (iui_init)(config).
 */
#define iui_init(...) iui_init_checked(__VA_ARGS__, IUI_CONFIG_SIGNATURE)

/* Returns the first error recorded since iui_begin_frame(), or IUI_OK. Read it
 * after iui_end_frame(): the next iui_begin_frame() clears it.
 */
iui_status iui_get_status(const iui_context *ctx);

/* Fill @out with the context's memory categories and the high-water marks of
 * its fixed tables. Marks are never lowered by a frame: they cover every frame
 * since the context was created. With @reset set, the marks restart from zero
 * after being read, so call it between frames. The window table and the text
 * cache only grow, so their marks are their current fill and a reset does not
 * change them.
 *
 * Returns false and writes nothing for NULL arguments.
 */
bool iui_get_memory_stats(iui_context *ctx,
                          iui_memory_stats_t *out,
                          bool reset);

/* Returns what the error from iui_get_status() is about (IUI_DETAIL_NONE if
 * none)
 */
iui_status_detail_t iui_get_status_detail(const iui_context *ctx);

/* Input event kinds for iui_input() */
typedef enum {
    IUI_INPUT_MOUSE_POS,     /* pointer position: x, y */
    IUI_INPUT_MOUSE_BUTTONS, /* button edges: pressed, released */
    IUI_INPUT_KEY,           /* navigation key: key */
    IUI_INPUT_CHAR,          /* text character: codepoint */
    IUI_INPUT_MODIFIERS,     /* Ctrl/Shift/Alt state: modifiers */
    IUI_INPUT_SCROLL,        /* wheel or trackpad delta: x, y */
} iui_input_type_t;

/* One input event; only the members named for its type are read
 *
 * Scroll sign: IUI_INPUT_SCROLL uses the sign of a wheel that turns up and away
 * from the user, as SDL reports it. A positive y scrolls content toward its
 * start (the view moves up); a negative y, a wheel turned down, scrolls toward
 * its end. A positive x scrolls toward the start horizontally (left). A port
 * that reads a device with the opposite sign, such as a browser's deltaY where
 * positive is down, negates it before it calls iui_input().
 */
typedef struct {
    iui_input_type_t type;
    float x, y;        /* MOUSE_POS: screen pixels; SCROLL: delta, see below */
    uint8_t pressed;   /* MOUSE_BUTTONS: buttons pressed */
    uint8_t released;  /* MOUSE_BUTTONS: buttons released */
    uint8_t modifiers; /* MODIFIERS: bitfield of iui_modifier_t flags */
    int key;           /* KEY: key code from iui_key_code_t, or ASCII */
    int codepoint;     /* CHAR: Unicode code point (see below) */
} iui_input_t;

/* Delivers one input event. Events apply in call order; send all of a frame's
 * events between iui_end_frame() and the next iui_begin_frame() (or before the
 * widgets run).
 *
 * MOUSE_BUTTONS accumulates button edges until iui_end_frame(). A button both
 * pressed and released in one event is a click: the press came first. Report
 * edges in event order, sending a MOUSE_POS before each press and each release,
 * so the release of one click and the press of the next are never merged into
 * one event; split that way, the button stays held and the release is not
 * attributed to the new press. The positions recorded at the left press and
 * release decide where the click started and ended (a modal, for one, is
 * dismissed only by a click that started and ended outside it), however the
 * pointer moves before the frame.
 *
 * CHAR: the focused field inserts the code point as UTF-8. Control characters
 * (below 32) are ignored; surrogates and values past U+10FFFF insert U+FFFD.
 * One code point per frame: a later event in the same frame replaces an earlier
 * one. KEY likewise keeps the latest key of the frame.
 *
 * SCROLL accumulates until a scroll region consumes it; a region applies it
 * when the pointer is over its viewport.
 *
 * A NULL ctx or event is ignored.
 */
void iui_input(iui_context *ctx, const iui_input_t *event);

/* Returns the current theme, or NULL if ctx is NULL. */
const iui_theme_t *iui_get_theme(const iui_context *ctx);

/* Returns the built-in light theme (warm beige tones) */
const iui_theme_t *iui_theme_light(void);

/* Returns the built-in dark theme */
const iui_theme_t *iui_theme_dark(void);

/* Builds a theme from a seed color (0xAARRGGBB, alpha ignored) by the Material
 * color algorithm: CAM16 hue of the seed, TonalSpot palettes, contrast level 0;
 * @dark selects the dark tones. Every color of @out is opaque. A gray seed has
 * no hue and yields the scheme of hue 0.
 *
 * Returns false, leaving @out alone, if @out is NULL.
 *
 * Available only when the library is built with CONFIG_FEATURE_DYNAMIC_COLOR
 * (off by default). It costs a few dozen color solves in single-precision
 * float: call it when the seed or the mode changes, never per frame, and pass
 * the result to iui_set_theme(). See docs/dynamic-color.md.
 */
bool iui_theme_from_seed(uint32_t argb, bool dark, iui_theme_t *out);

/* Sets the current theme. Pass NULL to keep current theme unchanged. Changes
 * take effect immediately for subsequent draw calls.
 */
void iui_set_theme(iui_context *ctx, const iui_theme_t *theme);

/* Style descriptor: the type scale, shape and spacing tokens of one context.
 *
 * Set @version to IUI_STYLE_VERSION and @size to sizeof(iui_style). A later
 * library version will accept this layout by its @size, so a client built
 * against this header keeps working. A NULL table keeps the context's current
 * one, so a descriptor can change a single kind of token.
 *
 *   iui_spacing_tokens tight = {0.f, 2.f, 4.f, 6.f, 8.f, 12.f, 16.f, 24.f};
 *   iui_set_style(ctx, &(iui_style) {.version = IUI_STYLE_VERSION,
 *                                    .size = sizeof(iui_style),
 *                                    .spacing = &tight});
 */
#define IUI_STYLE_VERSION 1u

typedef struct {
    uint32_t version; /* IUI_STYLE_VERSION */
    uint32_t size;    /* sizeof(iui_style) of the caller */
    const iui_typography_scale *typography; /* sizes in px; NULL keeps */
    const iui_shape_tokens *shapes;         /* corner radii in px; NULL keeps */
    const iui_spacing_tokens *spacing;      /* gaps in px; NULL keeps */
} iui_style;

/* Replaces the tokens the descriptor names in @ctx; other contexts and the
 * built-in defaults are untouched. A context starts with the defaults listed in
 * docs/customization.md, and a descriptor that repeats them changes no pixel.
 * The change applies to the next draw call. Button, card, chip and text field
 * read the shape tokens: a button's pill takes @full when that is above zero
 * and below half its height, and the others move their built-in radius by how
 * far @large (card), @medium (chip) or @small (text field) is from the default
 * table.
 *
 * Every size and distance must be finite, from 0 to 4096, and the ten roles of
 * iui_text_style_t must be above zero.
 *
 * Returns false, leaving the context as it was, if @ctx or @style is NULL, the
 * version is not 1, @size is smaller than the version 1 layout or a value is
 * out of range.
 */
bool iui_set_style(iui_context *ctx, const iui_style *style);

/* Widget identity
 *
 * Labeled controls (buttons, checkboxes, radios, switches) are identified by
 * their label within the current ID scope. Outside any scope the window and
 * position are mixed in, so equal labels at different places stay distinct.
 * Inside a scope the position is ignored, so the identity survives layout
 * changes such as scrolling. A label repeated in the same scope within one
 * frame is still a distinct widget, told apart by draw order.
 *
 * iui_push_id() opens a scope keyed by @data, nested in the current one. Use a
 * unique key per scope and pair each successful push with iui_pop_id() within
 * the frame.
 *
 * Returns false on invalid data or stack overflow.
 */
bool iui_push_id(iui_context *ctx, const void *data, size_t size);

/* Pop an identifier from the ID stack */
void iui_pop_id(iui_context *ctx);

/* Layout: boxes, grids and tables
 *
 * One lifecycle opens each: iui_layout_begin(), then iui_layout_next() for each
 * cell, then iui_layout_end(). The kind in iui_layout_opts_t picks the layout.
 * iui_layout_begin() returns false, pushing nothing, outside a window, for
 * options the kind cannot use, and past a capacity (see docs/capacity.md). Like
 * iui_push_id(), pair only a successful begin with iui_layout_end(). An end
 * closes the innermost layout that is open.
 *
 * IUI_LAYOUT_BOX: flexbox-like, supports FIXED, GROW and PERCENT sizing with
 * min/max constraints. Boxes nest up to IUI_MAX_LAYOUT_DEPTH levels; gap and
 * padding snap to 4dp. Fails for a child_count outside
 * 1..IUI_MAX_LAYOUT_CHILDREN. Each iui_layout_next() returns the next child's
 * rect and makes it the layout.
 *
 *   iui_sizing_t sizes[] = { IUI_FIXED(200), IUI_GROW(1) };
 *   if (iui_layout_begin(ctx, &(iui_layout_opts_t){
 *           .direction = IUI_DIR_ROW, .child_count = 2,
 *           .sizes = sizes, .gap = 8,
 *       })) {
 *       iui_rect_t left = iui_layout_next(ctx, NULL);
 *       // ... draw widgets in left ...
 *       iui_rect_t right = iui_layout_next(ctx, NULL);
 *       // ... draw widgets in right ...
 *       iui_layout_end(ctx);
 *   }
 *
 * IUI_LAYOUT_GRID: cols columns of cell_w by cell_h cells, pad apart. Begin
 * makes the first cell the layout, so read it with iui_get_layout_rect();
 * iui_layout_next() moves to the following cell (call it after each cell's
 * widget, the last one included or not) and returns it. End returns to normal
 * row layout below the last row that holds a cell: a row begun by the final
 * next takes no space while nothing has been drawn in it. Fails, with
 * IUI_ERR_MISUSE and IUI_DETAIL_NESTED_LAYOUT, when a grid or a table is
 * already open; fails for cols below 1, and for a grid wider than the window
 * (IUI_DETAIL_GRID_WIDTH; an auto-sized window grows instead).
 *
 * IUI_LAYOUT_TABLE: cols columns in the caller's iui_table_state, widths per
 * column positive for fixed pixels and negative for a flex ratio. Each
 * iui_layout_next() draws one cell of text, printf-style, left to right, and
 * returns its rect; a row ends, and the next begins, after cols cells. With
 * header set the first row is the header. End moves the layout below the last
 * row, and finishes a row left partly filled. Fails when a table or a grid is
 * already open, and for cols outside 1..IUI_MAX_TABLE_COLS.
 *
 *   static iui_table_state table;
 *   if (iui_layout_begin(ctx, &(iui_layout_opts_t){
 *           .kind = IUI_LAYOUT_TABLE, .table = &table, .cols = 2,
 *           .widths = (float[]){-1, 80}, .header = true})) {
 *       iui_layout_next(ctx, "Name");
 *       iui_layout_next(ctx, "Qty");
 *       iui_layout_next(ctx, "Apples");
 *       iui_layout_next(ctx, "%d", 3);
 *       iui_layout_end(ctx);
 *   }
 *
 * @text is the cell text of a table and is ignored by a box and a grid, so pass
 * NULL there. An empty rect comes back when nothing is open, a box has no child
 * left, or a table cell has no text.
 */
bool iui_layout_begin(iui_context *ctx, const iui_layout_opts_t *opts);
iui_rect_t iui_layout_next(iui_context *ctx, const char *text, ...);
void iui_layout_end(iui_context *ctx);

/* MD3 adaptive layout metrics for a viewport width in dp. */
typedef struct {
    iui_size_class_t size_class;
    int columns;
    float margin, gutter;
} iui_layout_metrics_t;

iui_layout_metrics_t iui_layout_metrics(float width);

/* @ctx: current UI context
 * @delta_time: elapsed time in seconds since the previous frame
 */
void iui_begin_frame(iui_context *ctx, float delta_time);

/* Begins a new window
 * @ctx: current UI context
 * @name: unique name, hashed under the hood
 * @x: initial x position, can be changed by the user
 * @y: initial y position, can be changed by the user
 * @width: initial width in pixels, can be changed by the user
 * @height: initial height in pixels, can be changed by the user
 * @options: combination of options from iui_window_option_t
 *
 * Windows stack in draw order: one begun later in the frame is on top, and from
 * the next frame on it takes the pointer where it covers windows drawn before
 * it, so one click reaches only the topmost window.
 *
 * Returns true on success. Call iui_end_window only after a successful begin.
 */
bool iui_begin_window(iui_context *ctx,
                      const char *name,
                      float x,
                      float y,
                      float width,
                      float height,
                      uint32_t options);

/* Displays text according to the alignment
 * @ctx: current UI context
 * @alignment: text alignment (left, center, right)
 * @string: can contain format expression (i.e %f) and additional params
 */
void iui_text(iui_context *ctx,
              iui_text_alignment_t alignment,
              const char *string,
              ...);

/* Moves the cursor to the next line, acts like a carriage return (CR) */
void iui_newline(iui_context *ctx);

/* MD3 Divider - horizontal visual separator
 *
 * Reference: https://m3.material.io/components/divider
 * - Height: 1dp
 * - Color: outline_variant token
 * - Vertical margins: 8dp above and below
 */
void iui_divider(iui_context *ctx);

/* Displays a segmented control with mutually exclusive options
 * @ctx: current UI context
 * @entries: array of strings, must have a size of num_entries
 * @num_entries: number of entries in the array
 * @selected: pointer to the index of the active segment
 *
 * Returns an iui_value_result: choosing another segment changes and commits at
 * once, and pressing the chosen one only activates.
 */
iui_value_result iui_segmented(iui_context *ctx,
                               const char *const *entries,
                               uint32_t num_entries,
                               uint32_t *selected);

/* Horizontal MD3 slider
 *
 * Supports custom colors, value indicator bubble, start/end labels and tick
 * marks: with options->show_ticks a dot marks each step of a stepped slider,
 * and one at the end of the track when the last step stops short of it, unless
 * the steps are closer than IUI_SLIDER_TICK_MIN_GAP dp apart or more than
 * IUI_SLIDER_TICK_MAX. The dots are in on_primary over the active track and
 * on_surface_variant over the inactive one, so a custom track color needs a
 * contrast with them. A disabled slider keeps its dots, dimmed.
 *
 * Reference: https://m3.material.io/components/sliders/specs
 * @ctx: current UI context
 * @value: the value, read and written back when it changes; a value outside
 *         [min, max] or off the step is brought onto it and reported as changed
 * @min: minimum allowed value
 * @max: maximum allowed value
 * @step: increment step (0 = continuous)
 * @options: configuration options (NULL = use defaults); a field label goes
 *           in options->start_text. A slider has no label of its own to keep
 *           its identity, so it is known by its place in the layout: its drag
 *           and its animation are lost when a row is inserted above it, and so
 *           is its keyboard focus unless start_text alone names it in its
 *           window and iui_push_id() scope. Give options->id (a name, unique
 *           among the focusable widgets of that window and scope) to keep them;
 *           it is also the name iui_set_focus() takes, ahead of start_text.
 *
 * Returns an iui_value_result: activated on the frame a press lands on the
 * thumb or the track, changed on each frame the value moves (a track click
 * glides the thumb over several frames), committed once when the drag ends or
 * the thumb reaches the clicked point, and at once (with activated) for an
 * arrow key, Home or End on a focused slider that moves it. A disabled slider
 * reports nothing and lets go of a drag. Nothing happens, and nothing is
 * reported, for a NULL @value or a range with max <= min.
 *
 *   if (iui_slider(ctx, &volume, 0.f, 100.f, 1.f,
 *                  &(iui_slider_options) {.start_text = "Volume"}).committed)
 *       save_volume(volume);
 */
iui_value_result iui_slider(iui_context *ctx,
                            float *value,
                            float min,
                            float max,
                            float step,
                            const iui_slider_options *options);

/* Range slider with two thumbs for selecting a value range
 * @state: range slider state (value_low/value_high updated by widget)
 * @min: minimum allowed value
 * @max: maximum allowed value
 * @step: quantization step (0 = continuous)
 * @options: optional slider appearance/behavior (NULL for defaults)
 *
 * Returns an iui_value_result with the meanings of iui_slider(): changed when
 * either value moved, committed when a thumb is let go or a key moved one. Each
 * enabled thumb is a Tab stop, low then high, named by options->id or else
 * options->start_text; with an id both keep the focus when the layout moves.
 */
iui_value_result iui_range_slider(iui_context *ctx,
                                  iui_range_slider_state *state,
                                  float min,
                                  float max,
                                  float step,
                                  const iui_slider_options *options);

/* Checkbox state: MIXED is drawn as a dash, for a parent of children that are
 * partly checked; the caller sets it from its children.
 */
typedef enum {
    IUI_CHECKBOX_UNCHECKED, /* the zero value */
    IUI_CHECKBOX_CHECKED,
    IUI_CHECKBOX_MIXED,
} iui_checkbox_state_t;

/* Displays a checkbox with a label
 * @ctx: current UI context
 * @label: text displayed next to the checkbox
 * @state: pointer to the state
 *
 * Returns an iui_value_result: a click, or Enter while focused, moves an
 * unchecked box to checked and a checked one to unchecked, and a mixed one to
 * checked, and reports changed, committed and activated together. Draws nothing
 * and reports nothing when @label or @state is NULL.
 */
iui_value_result iui_checkbox(iui_context *ctx,
                              const char *label,
                              iui_checkbox_state_t *state);

/* Displays a radio button with a label
 * @ctx: current UI context
 * @label: text displayed next to the radio button
 * @group_value: pointer to the group's selected value
 * @button_value: value this button represents
 *
 * Returns an iui_value_result: a click, or Enter while focused, activates the
 * button; it changes and commits only if another button was chosen before.
 * Draws nothing and reports nothing when @label or @group_value is NULL.
 */
iui_value_result iui_radio(iui_context *ctx,
                           const char *label,
                           int *group_value,
                           int button_value);



/* Returns the current layout rect (value copy), useful for custom rendering */
iui_rect_t iui_get_layout_rect(const iui_context *ctx);

/* Returns the current window's stored position
 *
 * Used by scroll containers and custom layout widgets.
 * Returns (0,0,0,0) if no window is active.
 */
iui_rect_t iui_get_window_rect(const iui_context *ctx);

/* Returns the height remaining from the current layout cursor to the bottom of
 * the window clip rect. Unlike iui_get_window_rect(), this reads the live clip
 * stack so it correctly accounts for title bars and padding without callers
 * needing to know the internal geometry.
 * Returns 0 if no window is active.
 *
 * Note: always reads the window-level clip, not any nested scroll clip. Use
 * this when sizing widgets that must fill the rest of the window (e.g. nav
 * rail, list views that are NOT inside a scroll region).
 */
float iui_get_remaining_height(const iui_context *ctx);

/* Reports minimum content width requirement for auto-sizing windows. Widgets
 * call this to indicate their required width. The window will expand to fit if
 * window_auto_width flag is set.
 */
void iui_require_content_width(iui_context *ctx, float width);

/* Ends the current window. Must match iui_begin_window() */
void iui_end_window(iui_context *ctx);

/* Ends the current frame. Must match iui_begin_frame(). Until next frame no
 * more calls to lean_ui.
 */
void iui_end_frame(iui_context *ctx);

/* Draw a line from (x0, y0) to (x1, y1) with specified width and color
 * @ctx: current UI context
 * @x0: start point x coordinate
 * @y0: start point y coordinate
 * @x1: end point x coordinate
 * @y1: end point y coordinate
 * @width: line width in pixels
 * @color: ARGB color value
 *
 * Returns true if the primitive was drawn
 */
bool iui_draw_line(iui_context *ctx,
                   float x0,
                   float y0,
                   float x1,
                   float y1,
                   float width,
                   uint32_t color);

/* Draw a circle at (cx, cy) with radius
 * @ctx: current UI context
 * @cx: circle center x coordinate
 * @cy: circle center y coordinate
 * @radius: circle radius in pixels
 * @fill_color: interior color (0 = no fill)
 * @stroke_color: outline color (0 = no stroke)
 * @stroke_width: outline thickness in pixels
 *
 * Returns true if the primitive was drawn
 */
bool iui_draw_circle(iui_context *ctx,
                     float cx,
                     float cy,
                     float radius,
                     uint32_t fill_color,
                     uint32_t stroke_color,
                     float stroke_width);

/* Draw an arc at (cx, cy) with radius from start_angle to end_angle
 * @ctx: current UI context
 * @cx: arc center x coordinate
 * @cy: arc center y coordinate
 * @radius: arc radius in pixels
 * @start_angle: start angle in radians (0 = right, PI/2 = down)
 * @end_angle: end angle in radians
 * @width: arc line width in pixels
 * @color: ARGB color value
 *
 * A NaN or infinite angle draws nothing (the renderer is not called) and
 * returns true, even when the renderer has no draw_arc. The bundled software
 * port draws a sweep of a full turn or more as a closed ring with no caps; a
 * sweep short of 2*PI by less than 1e-4 rad (plus two float ulps of the end
 * angle) also counts as a full turn, so float rounding of "start + 2*PI" does
 * not leave a gap.
 *
 * Returns true if the primitive was handled, false if the renderer has no
 * draw_arc callback
 */
bool iui_draw_arc(iui_context *ctx,
                  float cx,
                  float cy,
                  float radius,
                  float start_angle,
                  float end_angle,
                  float width,
                  uint32_t color);

/* Check if vector primitives are available */
bool iui_has_vector_primitives(const iui_context *ctx);

/* MD3 Motion System API
 *
 * Reference: https://m3.material.io/styles/motion
 */

/* Apply an MD3 easing curve to a normalized time value (0.0 to 1.0)
 *
 * Returns eased value (0.0 to 1.0)
 */
float iui_ease(float t, iui_easing_t easing);

/* Calculate animation progress from elapsed time using motion config
 * @elapsed: elapsed time in seconds
 * @is_entering: true for enter/show, false for exit/hide
 * @config: motion configuration with duration and easing
 *
 * Returns eased value (0.0 to 1.0), clamped to [0,1]
 */
float iui_motion_progress(float elapsed,
                          bool is_entering,
                          const iui_motion_config *config);

/* Component state helper functions
 *
 * Get the current state of a component based on bounds and interaction.
 * IUI_STATE_PRESSED is reported on the frame of a left press made on it, tested
 * at the position saved for the press, since the pointer may have moved on
 * before the frame ran; IUI_STATE_HOVERED follows the live pointer. Both count
 * only the part of @bounds the current clip shows, and a point covered by a
 * window, sheet or drawer drawn over the component in the previous frame does
 * not reach it.
 *
 * Returns IUI_STATE_DEFAULT while input to it is blocked, for instance while a
 * modal is open and the component is not part of the top modal's content.
 */
iui_state_t iui_get_component_state(iui_context *ctx,
                                    iui_rect_t bounds,
                                    bool disabled);

/* MD3 Elevation/Shadow System
 *
 * Creates depth perception through dual-shadow rendering (ambient + key)
 *
 * Material Design 3 uses two shadow types for realistic depth:
 * - Key shadow (umbra): Directional from light above, creates primary depth
 * - Ambient shadow (penumbra): Omnidirectional soft glow around edges
 *
 * Shadow uses theme.shadow color (typically black) with per-layer alpha.
 * Configuration can be overridden via compile-time defines:
 * - IUI_SHADOW_KEY_LAYERS (default 3), IUI_SHADOW_AMBIENT_LAYERS (default 2)
 * - IUI_SHADOW_KEY_ALPHA (default 0.15), IUI_SHADOW_AMBIENT_ALPHA (default
 *   0.08)
 *
 * Elevation levels correspond to MD3 component types:
 * - elevation_0: Flat surfaces (no shadow)
 * - elevation_1: Cards, chips (subtle depth)
 * - elevation_2: Buttons, FAB (interactive depth)
 * - elevation_3: Menus, dialogs (overlay depth)
 * - elevation_4: Navigation drawers (high prominence)
 * - elevation_5: Modals, popovers (maximum depth)
 *
 * Draw shadow behind an element (call before drawing the element)
 */
void iui_draw_shadow(iui_context *ctx,
                     iui_rect_t bounds,
                     float corner_radius,
                     iui_elevation_t level);

/* Convenience: draw a rounded box with shadow behind it
 *
 * Combines iui_draw_shadow + draw_box in one call
 */
void iui_draw_elevated_box(iui_context *ctx,
                           iui_rect_t bounds,
                           float corner_radius,
                           iui_elevation_t level,
                           uint32_t color);

/* Clip stack functions for nested clipping regions
 *
 * Returns true on success, false if stack overflow
 */
bool iui_push_clip(iui_context *ctx, iui_rect_t rect);
void iui_pop_clip(iui_context *ctx);

/* Overlays
 *
 * Every overlay (user modal, menu, dialog, snackbar, sheets, drawer,
 * full-screen dialog, search view, date and time pickers) shares one lifecycle:
 *
 *   iui_overlay_open()   make it visible (or arm it, for a snackbar)
 *   iui_overlay_begin()  every frame: draw it and return its result
 *   iui_overlay_item()   add an item (menu, full-screen dialog, search view)
 *   iui_overlay_end()    finish the content begun by a true begin
 *   iui_overlay_close()  dismiss it
 *
 * The caller owns the kind's state structure (iui_menu_state, iui_dialog_state,
 * ...) and passes it in @state; the kind in iui_overlay_opts_t says which
 * structure that is. One iui_overlay_opts_t can serve every call of an overlay.
 * Each kind reads only the fields listed for it; the rest are ignored.
 *
 *   kind               open                       begin
 *   MODAL              (none; state is NULL)      id
 *   MENU               x, y                       menu (NULL = defaults)
 *   DIALOG             title, message, buttons    screen_w, screen_h
 *   SNACKBAR           message, buttons,          screen_w, screen_h
 *                      duration
 *   BOTTOM_SHEET       -                          screen_w, screen_h
 *   SIDE_SHEET         -                          screen_w, screen_h
 *   NAV_DRAWER         -                          (drawn by iui_nav_begin)
 *   FULLSCREEN_DIALOG  title                      screen_w, screen_h
 *   SEARCH_VIEW        -                          screen_w, screen_h,
 *                                                 placeholder
 *   DATE_PICKER        year, month, day           screen_w, screen_h
 *   TIME_PICKER        hour, minute, use_24h      screen_w, screen_h
 *
 * A kind whose module is disabled in the build does nothing and reports false,
 * 0 or -1 from the calls below as for a closed overlay.
 *
 * Modals nest: user modals and built-in overlays share one small stack of
 * owners. An overlay opened while another is open is pushed above it, and only
 * the top owner's content receives input; owners below it are blocked until it
 * closes. An overlay whose begin call is skipped for a whole frame is closed at
 * the end of that frame, so stop calling iui_overlay_begin() and its blocking
 * goes away by itself.
 *
 * Render background windows and widgets first: they are blocked while an
 * overlay is open. Content drawn between a begin that returned true and its end
 * receives input.
 */
typedef enum {
    IUI_OVERLAY_MODAL,             /* arbitrary content between begin and end */
    IUI_OVERLAY_MENU,              /* iui_menu_state */
    IUI_OVERLAY_DIALOG,            /* iui_dialog_state */
    IUI_OVERLAY_SNACKBAR,          /* iui_snackbar_state */
    IUI_OVERLAY_BOTTOM_SHEET,      /* iui_bottom_sheet_state */
    IUI_OVERLAY_SIDE_SHEET,        /* iui_side_sheet_state */
    IUI_OVERLAY_NAV_DRAWER,        /* iui_nav_drawer_state */
    IUI_OVERLAY_FULLSCREEN_DIALOG, /* iui_fullscreen_dialog_state */
    IUI_OVERLAY_SEARCH_VIEW,       /* iui_search_view_state */
    IUI_OVERLAY_DATE_PICKER,       /* iui_date_picker_state */
    IUI_OVERLAY_TIME_PICKER,       /* iui_time_picker_state */
} iui_overlay_kind_t;

typedef struct {
    iui_overlay_kind_t kind;
    void *state;              /* the kind's state structure (NULL for MODAL) */
    float screen_w, screen_h; /* begin: the screen, for placing the overlay */
    const char *id;           /* MODAL: unique identifier */
    float x, y;               /* MENU: where the menu appears */
    const iui_menu_options *menu; /* MENU: customization, or NULL */
    const char *title;            /* DIALOG, FULLSCREEN_DIALOG: title text */
    const char *message;          /* DIALOG, SNACKBAR: message text */
    /* DIALOG: semicolon-separated button labels; SNACKBAR: action label */
    const char *buttons;
    float duration;          /* SNACKBAR: seconds shown */
    const char *placeholder; /* SEARCH_VIEW: hint in the empty field */
    int year, month, day;    /* DATE_PICKER: initial date (4-digit year) */
    int hour, minute;        /* TIME_PICKER: initial time (hour 0-23) */
    bool use_24h;            /* TIME_PICKER: 24H format, else 12H with AM/PM */
} iui_overlay_opts_t;

/* Show the overlay, in the state described by @o. Snackbars start their timer
 * and pickers take their initial value here. A NULL @o or state (other than for
 * MODAL, which has none) is ignored. @ctx is not read, and may be NULL, except
 * by iui_overlay_close() of a MODAL.
 */
void iui_overlay_open(iui_context *ctx, const iui_overlay_opts_t *o);

/* Dismiss the overlay and reset its state. The modal it holds is released by
 * the next begin, or at the end of the next frame if it is no longer drawn. For
 * MODAL, closes the user modal being drawn, or else the topmost user modal,
 * together with any overlay opened inside it.
 */
void iui_overlay_close(iui_context *ctx, const iui_overlay_opts_t *o);

/* Draw the overlay for this frame. Call it every frame while the overlay may be
 * visible; for MODAL it begins (or, on later frames, re-enters) the modal named
 * by @o->id.
 *
 * Returns, by kind:
 *   MODAL, MENU, BOTTOM_SHEET, SIDE_SHEET, FULLSCREEN_DIALOG, SEARCH_VIEW:
 *     1 if it is visible: draw its content and call iui_overlay_end(). 0 if it
 *     is closed, or could not open (a modal: @ctx or @id is NULL, or the few
 *     slots for modals open at once are all taken); then skip its content and
 *     do not call iui_overlay_end(), which would end the enclosing modal
 *     instead.
 *   DIALOG: the clicked button index (0-N), or -1 if no button was clicked yet.
 *     Close the dialog after handling the click.
 *   SNACKBAR: 1 on the frame its action was clicked, else 0.
 *   DATE_PICKER, TIME_PICKER: 1 on the frame the user confirmed (the state's
 *     confirmed flag is set), else 0.
 *   NAV_DRAWER: always 0; the drawer is drawn by iui_nav_begin().
 *
 * DIALOG, SNACKBAR and the pickers draw everything themselves: they need no
 * iui_overlay_end(). A DIALOG or picker that has closed keeps drawing its
 * scrim, fading out over a few frames and blocking no input; call this every
 * frame until the scrim is gone, as while it was open.
 */
int iui_overlay_begin(iui_context *ctx, const iui_overlay_opts_t *o);

/* Finish the content of an overlay whose begin returned 1. A MODAL stays open
 * (and keeps blocking) until iui_overlay_close(), so clicks outside it can
 * still be detected with iui_overlay_dismissed(). A menu handles its
 * outside-click-to-close here.
 */
void iui_overlay_end(iui_context *ctx, const iui_overlay_opts_t *o);

/* Add an item to an overlay between its begin and end:
 *   MENU: a menu item (text, icons, trailing text, divider, gap, disabled).
 *     Returns true if it was clicked; dividers and gaps are not interactive.
 *   FULLSCREEN_DIALOG: an action button in the header, labelled item->text
 *     (max 2, rightmost is primary). Returns true if it was clicked.
 *   SEARCH_VIEW: a suggestion with item->leading_icon and item->text. Returns
 *     true if it was clicked.
 * Other kinds take no items and return false.
 */
bool iui_overlay_item(iui_context *ctx,
                      const iui_overlay_opts_t *o,
                      const iui_overlay_item_t *item);

/* True while the overlay is open. For MODAL, true while any modal (user modal
 * or built-in overlay) is open.
 */
bool iui_overlay_is_open(const iui_context *ctx, const iui_overlay_opts_t *o);

/* True on the release of a left click that started and ended outside the
 * topmost user modal, i.e. outside its widgets and any window begun inside it.
 * The release of the press that opened the modal is ignored, and so is every
 * click while a nested overlay is open above it. Built-in overlays dismiss
 * themselves.
 */
bool iui_overlay_dismissed(const iui_context *ctx);

/* MD3 Keyboard Focus System
 *
 * Reference: https://m3.material.io/foundations/interaction/states#focus
 *
 * Provides keyboard navigation and visual focus indicators for accessibility
 *
 * Features:
 * - Tab/Shift+Tab navigation between focusable widgets, driven by the
 *   application through iui_focus_next() and iui_focus_prev()
 * - Directional navigation: iui_focus_move() from the arrow keys or a D-pad
 * - Space activates like Enter; a port delivers it as the character U+0020
 * - Escape closes the topmost modal overlay: a dialog, full-screen dialog,
 *   menu, search view, date or time picker, or a modal sheet or drawer (not one
 *   with another overlay open above it). A standard sheet or drawer closes on
 *   it only while no modal is open. The key is consumed; the library handles
 *   it for nothing else, so call iui_clear_focus() from the application's key
 *   handler. Escape in a text field being edited ends the editing instead
 * - Visual focus indicator: 3dp primary color ring with 2dp offset, plus the
 *   theme's focus_ring outline inside the widget when it is set
 * - Focus state layer: 12% opacity
 *
 * Usage:
 *   // In the SDL input handler:
 *   if (key == SDLK_TAB) {
 *       if (shift_held)
 *           iui_focus_prev(ui);
 *       else
 *           iui_focus_next(ui);
 *   }
 *
 * Widgets automatically register for focus and show focus ring when focused.
 * Buttons, switches, checkboxes, radios, sliders and enabled text fields are in
 * the Tab order; a range slider has two stops, its low and its high thumb, in
 * that order. Focus on a slider moves its thumb with the arrow keys, Home and
 * End (a range slider's thumb never passes the other); Tab onto a text field
 * starts editing it, and Tab away, iui_clear_focus() or a click elsewhere ends
 * it. A focused slider and a text field being edited use the arrow keys
 * themselves: send such a key to iui_input(), or to iui_focus_move(), not both.
 * A widget's focus name is its label (a slider's id or start_text, a text
 * field's placeholder), looked up in the ID scope (see iui_push_id) that is
 * active where iui_set_focus() or iui_has_focus() is called; call them outside
 * any scope for widgets drawn outside one:
 *   iui_set_focus(ui, "OK");                 // before or after drawing it
 *   iui_button(ui, &(iui_button_options) {.label = "OK"});  // Enter activates
 *   if (iui_has_focus(ui, "OK")) { ... }
 *
 * Note: Focus is automatically cleared when mouse clicks occur.
 */

/* Focus the widget named @id in the current ID scope. If it has not been drawn
 * yet, focus moves to it when it is. With a repeated label the first one drawn
 * gets focus. NULL clears focus.
 */
void iui_set_focus(iui_context *ctx, const char *id);

/* True if the focused widget is named @id in the current ID scope */
bool iui_has_focus(const iui_context *ctx, const char *id);

/* Clear all keyboard focus */
void iui_clear_focus(iui_context *ctx);

/* Move focus to the next focusable widget (Tab key) */
void iui_focus_next(iui_context *ctx);

/* Move focus to the previous focusable widget (Shift+Tab) */
void iui_focus_prev(iui_context *ctx);

/* Direction for iui_focus_move() */
typedef enum iui_focus_direction {
    IUI_FOCUS_UP = 1,
    IUI_FOCUS_DOWN,
    IUI_FOCUS_LEFT,
    IUI_FOCUS_RIGHT,
} iui_focus_direction;

/* Move focus to the nearest focusable widget in @dir, for arrow keys or a
 * D-pad. Like iui_focus_next(), it takes effect at the end of the frame, on the
 * widgets that frame drew, and the last of the two calls in a frame wins. Among
 * the widgets of the same window whose centers lie that way, it picks the one
 * with the nearest center, preferring those within about 60 degrees of
 * @dir: down a grid column stays in the column, and down a list moves to the
 * next item. With nothing that way, focus wraps to the far side, in the same
 * row or column if there is one. With nothing focused it goes to the first
 * widget. Where the focused widget is in a scroll region and is out of its
 * view, the region scrolls to show it on the next frame; the same goes for
 * iui_focus_next() and iui_focus_prev(). Widgets with no iui_push_id() scope
 * are known by their position, which a scroll changes: give the widgets of a
 * scroll region a scope (or distinct labels), or focus may not follow them.
 * Positions are kept to 16 bits, so widgets more than 32767 pixels from the
 * origin cannot be told apart. An invalid @dir does nothing.
 */
void iui_focus_move(iui_context *ctx, iui_focus_direction dir);

/* Get the currently focused widget ID (0 if none) */
uint32_t iui_get_focused_id(const iui_context *ctx);

/* MD3 FAB (Floating Action Button) Component
 *
 * Reference: https://m3.material.io/components/floating-action-button
 *
 * Primary action button with elevated surface and prominent icon
 *
 * Variants:
 * - Standard FAB: 56dp square with 24dp icon
 * - Large FAB: 96dp square with 36dp icon
 * - Extended FAB: variable width with icon and label
 *
 * Colors (MD3):
 * - Container: primary_container
 * - Icon/Label: on_primary_container
 * - Elevation: Level 3 (elevation_3)
 *
 * Usage:
 *   // Standard FAB with add icon
 *   if (iui_button(ctx, &(iui_button_options) {.kind = IUI_BUTTON_KIND_FAB,
 *                                              .x = x, .y = y, .icon = "add"}))
 *       handle_add();
 *
 *   // Extended FAB with icon and label
 *   if (iui_button(ctx, &(iui_button_options) {
 *                          .kind = IUI_BUTTON_KIND_EXTENDED_FAB, .x = x, .y =
 * y, .icon = "edit", .label = "New message"})) handle_compose();
 *
 * Icon names: "add", "edit", "check", "close", "search", "favorite", "share"
 *
 * Note: FABs are positioned absolutely - they do not advance the layout cursor.
 * The caller should specify position using the x,y parameters.
 */

/* FAB size variants */
typedef enum iui_fab_size {
    IUI_FAB_STANDARD, /* 56dp */
    IUI_FAB_SMALL,    /* 40dp (for compact spaces) */
    IUI_FAB_LARGE     /* 96dp */
} iui_fab_size_t;

/* MD3 Icon Button Component
 *
 * Reference: https://m3.material.io/components/icon-buttons
 *
 * Compact buttons for actions with icons only
 *
 * Variants:
 * - Standard: No container, icon only with state layer on hover/press
 * - Filled: Solid primary container background
 * - Filled Tonal: Secondary container background (lower emphasis)
 * - Outlined: Transparent with outline border
 *
 * All variants:
 * - Size: 40dp container, 48dp touch target
 * - Icon size: 24dp
 * - State layers: hover (8%), focus (12%), pressed (12%)
 * - Toggle support for all variants
 *
 * Colors (MD3):
 * - Standard: on_surface_variant icon, no container
 * - Filled: on_primary icon, primary container
 * - Filled Tonal: on_secondary_container icon, secondary_container
 * - Outlined: on_surface_variant icon, outline border
 *
 * Usage:
 *   // Standard icon button
 *   if (iui_button(ctx, &(iui_button_options) {.kind = IUI_BUTTON_KIND_ICON,
 *                                              .icon = "settings"}))
 *       handle_settings();
 *
 *   // Toggle icon button (selected state)
 *   static bool bookmarked = false;
 *   iui_button(ctx, &(iui_button_options) {
 *                       .kind = IUI_BUTTON_KIND_ICON, .icon = "favorite",
 *                       .icon_style = IUI_ICON_BUTTON_FILLED,
 *                       .selected = &bookmarked});
 */
/* Icon names: "add", "edit", "check", "close", "search", "favorite", "share",
 * "compose", "settings", "menu", "more_vert", "more_horiz", "arrow_back",
 * "arrow_forward", "arrow_up", "arrow_down", "arrow_right", "bookmark",
 * "delete"; any other name draws a dot.
 *
 * Note: Icon buttons participate in layout (unlike FAB which is positioned
 * absolutely).
 */

/* Icon button style variants */
typedef enum iui_icon_button_style {
    IUI_ICON_BUTTON_STANDARD, /* no container, icon only */
    IUI_ICON_BUTTON_FILLED,   /* primary container */
    IUI_ICON_BUTTON_TONAL,    /* secondary container */
    IUI_ICON_BUTTON_OUTLINED, /* outline border */
} iui_icon_button_style_t;

/* Button forms
 *
 * One function draws every MD3 button form; @kind picks the form and the other
 * members are read only by the kinds named for them (the rest are ignored):
 *
 *   TEXT (the default, zero): a labelled pill in the layout. @label (required),
 *     @alignment of the button in the row, @style (IUI_BUTTON_TONAL by
 *     default).
 *   ICON: a 40dp icon button in the layout. @icon (required), @icon_style
 *     (IUI_ICON_BUTTON_STANDARD by default), and @selected: a toggle state
 *     flipped on click, or NULL for a plain (non-toggle) button.
 *   FAB: a floating action button, positioned absolutely (it does not advance
 *     the layout cursor) with its top-left corner at (@x, @y). @icon and
 *     @fab_size (IUI_FAB_STANDARD by default: 56dp; SMALL 40dp, LARGE 96dp).
 *   EXTENDED_FAB: a 56dp-high FAB with a label and a variable width, positioned
 *     like FAB at (@x, @y). @label (required), @icon (optional).
 *   FAB_MENU: a 56dp FAB at (@x, @y) that opens a menu of actions. @icon (the
 *     closed FAB), @items (required, @count labels from the top of the menu
 *     down, so the last is nearest the button), @item_icons (optional, one
 *     name per item), @open (required, the caller's flag: the FAB sets it, and
 *     Escape, the close button, an item or a press outside clears it), @label
 *     (optional, the accessible name of the FAB). While open the FAB becomes a
 *     close button and the items stack above it, right aligned with it; make
 *     room for them above @y. Returns true on the frame an item is chosen and
 *     sets @chosen, if given, to its index.
 *
 * Returns true if the button was clicked this frame; a kind whose module is
 * disabled in the build, or a missing required member, returns false.
 *
 * Usage:
 *   if (iui_button(ctx, &(iui_button_options) {.label = "OK",
 *                                              .alignment = IUI_ALIGN_CENTER}))
 *       handle_ok();
 *   if (iui_button(ctx, &(iui_button_options) {.kind = IUI_BUTTON_KIND_ICON,
 *                                              .icon = "settings"}))
 *       handle_settings();
 *   if (iui_button(ctx, &(iui_button_options) {.kind = IUI_BUTTON_KIND_FAB,
 *                                              .x = x, .y = y, .icon = "add"}))
 *       handle_add();
 *
 *   static bool menu_open;
 *   static const char *const items[] = {"Share", "Edit"};
 *   int which = -1;
 *   if (iui_button(ctx, &(iui_button_options) {
 *                           .kind = IUI_BUTTON_KIND_FAB_MENU, .x = x, .y = y,
 *                           .icon = "add", .items = items, .count = 2,
 *                           .open = &menu_open, .chosen = &which}))
 *       handle_item(which);
 */
typedef enum {
    IUI_BUTTON_KIND_TEXT,
    IUI_BUTTON_KIND_ICON,
    IUI_BUTTON_KIND_FAB,
    IUI_BUTTON_KIND_EXTENDED_FAB,
    IUI_BUTTON_KIND_FAB_MENU,
} iui_button_kind_t;

typedef struct {
    iui_button_kind_t kind;
    const char *label;                  /* TEXT, EXTENDED_FAB */
    iui_text_alignment_t alignment;     /* TEXT */
    iui_button_style_t style;           /* TEXT */
    const char *icon;                   /* ICON, FAB, EXTENDED_FAB */
    iui_icon_button_style_t icon_style; /* ICON */
    bool *selected;                     /* ICON */
    iui_fab_size_t fab_size;            /* FAB */
    float x, y;                         /* FAB, EXTENDED_FAB, FAB_MENU */
    const char *const *items;           /* FAB_MENU: @count labels */
    const char *const *item_icons;      /* FAB_MENU: icon names, or NULL */
    uint32_t count;                     /* FAB_MENU: 1 to IUI_FAB_MENU_MAX */
    bool *open;                         /* FAB_MENU: shown while true */
    int *chosen;                        /* FAB_MENU: set to the item pressed */
} iui_button_options;

bool iui_button(iui_context *ctx, const iui_button_options *options);

/* Button group and split button
 *
 * Reference: https://m3.material.io/components/button-groups
 *            https://m3.material.io/components/split-button
 *
 * One row of 40dp buttons that share a shape language:
 *   CONNECTED  buttons 2dp apart, rounded only on the outer corners of the row
 *              and fully round when selected; the replacement for the
 *              segmented control
 *   STANDARD   buttons 8dp apart, each fully round
 *   SPLIT      a label button and a 48dp trailing button with a chevron; the
 *              trailing button toggles @menu_open, which the caller shows as a
 *              menu
 *
 * A group with @selected is a set of toggle buttons: with @multi, @selected
 * holds a bit mask of the pressed buttons, else the index of the chosen one (a
 * value of IUI_BUTTON_GROUP_MAX or more chooses none). Without @selected the
 * buttons are plain actions. @style is FILLED, TONAL, ELEVATED, OUTLINED or
 * TEXT; an outlined or text group rests on the surface, and a selected outlined
 * button is inverse_surface. A button with an icon name in @icons and no label
 * is an icon-only button, 52dp wide. The row starts at the left of the layout
 * and shrinks to fit its width.
 *
 * Usage:
 *   static uint32_t view = 0;
 *   const char *labels[] = {"Day", "Week", "Month"};
 *   iui_button_group(ctx, &(iui_button_group_options) {
 *       .labels = labels, .count = 3, .selected = &view});
 */
typedef enum {
    IUI_BUTTON_GROUP_CONNECTED,
    IUI_BUTTON_GROUP_STANDARD,
    IUI_BUTTON_GROUP_SPLIT,
} iui_button_group_kind_t;

typedef struct {
    iui_button_group_kind_t kind;
    const char *const *labels; /* @count labels (a NULL one is icon-only, with
                                * an icon), or NULL for an all-icon group; SPLIT
                                * uses the first only
                                */
    uint32_t count;            /* 2 to IUI_BUTTON_GROUP_MAX; SPLIT ignores it */
    iui_button_style_t style;  /* any style; TONAL is the zero value */
    uint32_t *selected;        /* toggle state, or NULL for action buttons */
    bool multi;                /* @selected is a bit mask, not an index */
    bool *menu_open;           /* SPLIT: toggled by the trailing button */
    const char *const *icons;  /* @count icon names for the icon-only buttons,
                                * or NULL
                                */
} iui_button_group_options;

/* Draws the row and returns the index of the button pressed this frame (for
 * SPLIT 0 is the label button and 1 the trailing one), or -1 for none.
 */
int iui_button_group(iui_context *ctx, const iui_button_group_options *options);

/* MD3 Top App Bar Component
 *
 * Reference: https://m3.material.io/components/top-app-bar/specs
 *
 * Primary navigation and contextual actions at the top of screens
 *
 * Variants:
 * - Small: 64dp fixed, title_large, leading nav icon + trailing actions
 * - Center-aligned: 64dp fixed, centered title
 * - Medium: 112dp→64dp on scroll, headline_small, prominent title area
 * - Large: 152dp→64dp on scroll, headline_small, larger title area
 *
 * Features:
 * - Leading navigation icon (menu or back arrow)
 * - Up to 3 trailing action icons
 * - Scroll-driven collapse animation for Medium/Large variants
 * - Color transition: surface → surface_container on scroll
 * - Elevation transition: Level 0 → Level 2 on scroll
 *
 * Colors (MD3):
 * - Container: surface (default), surface_container (scrolled)
 * - Title: on_surface
 * - Icons: on_surface_variant
 *
 * Usage:
 *   bool nav_clicked = iui_top_app_bar(ctx, "Title", IUI_APPBAR_SMALL, 0.f);
 *   if (iui_top_app_bar_action(ctx, "search")) handle_search();
 *   if (iui_top_app_bar_action(ctx, "more_vert")) handle_menu();
 *   if (nav_clicked) toggle_drawer();
 *
 * For collapsible variants, pass scroll_offset from scroll container:
 *   bool nav = iui_top_app_bar(ctx, "Title", IUI_APPBAR_MEDIUM,
 *                              scroll_state.scroll_y);
 *
 * Note: Top App Bar occupies full layout width and advances the layout cursor.
 */

/* Top App Bar
 * @title: displayed title text
 * @size: IUI_APPBAR_SMALL, _CENTER, _MEDIUM or _LARGE
 * @scroll_offset: scroll position for collapse animation (0.f for fixed bars)
 *
 * Returns true if navigation icon was clicked
 */
bool iui_top_app_bar(iui_context *ctx,
                     const char *title,
                     iui_appbar_size_t size,
                     float scroll_offset);

/* Top App Bar Action Icon
 *
 * Call after iui_top_app_bar() for each trailing action (max 3). Icons are
 * positioned right-to-left in call order.
 * Returns true if this action icon was clicked
 */
bool iui_top_app_bar_action(iui_context *ctx, const char *icon);

/* MD3 Tabs Component
 *
 * Reference: https://m3.material.io/components/tabs
 *
 * Horizontal navigation component for switching between content views
 *
 * Variants:
 * - Primary tabs: Main navigation with label only or icon + label
 * - Secondary tabs: Sub-navigation within content (text only)
 *
 * Features:
 * - Animated active indicator in primary: content-width, 3dp, rounded top
 *   corners for primary tabs; full tab width, 2dp for secondary tabs
 * - Indicator slides between tabs on selection change
 * - Equal-width distribution across container
 * - State layers for hover/press feedback
 *
 * Dimensions (MD3):
 * - Height: 48dp
 * - Minimum tab width: 90dp, requested from auto-sizing windows; tabs in a
 *   narrower container shrink to share its width and clip their content
 * - Indicator height: 3dp primary, 2dp secondary
 * - Primary indicator width: the tab content, at least 24dp
 * - Icon size: 24dp
 *
 * Colors (MD3):
 * - Active: primary (indicator and text/icon)
 * - Inactive: on_surface_variant
 * - Container: surface
 *
 * Usage:
 *   static int selected_tab = 0;
 *   const char *labels[] = {"Home", "Search", "Settings"};
 *   if (iui_tabs(ctx, &selected_tab, 3, labels, NULL, IUI_TAB_PRIMARY).changed) {
 *       // Handle tab change
 *   }
 *
 * Note: Tabs occupy full layout width and advance the layout cursor.
 */

typedef enum iui_tab_style {
    IUI_TAB_PRIMARY,   /* content-width indicator, top-level destinations */
    IUI_TAB_SECONDARY, /* full-width indicator, content within a page */
} iui_tab_style_t;

/* Tabs
 * @selected: the selected tab index, read and written back when another tab is
 *            chosen; an index outside the tabs is brought onto them and
 *            reported as changed alone (not committed)
 * @count: number of tabs
 * @labels: @count tab labels
 * @icons: optional @count icon names (see iui_draw_icon) shown above the
 *            labels, or NULL for text only
 * @style: primary or secondary tabs
 *
 * Returns an iui_value_result:
 * - activated: a tab was pressed, the selected one included;
 * - changed and committed, together: another tab was pressed, and *@selected
 *   now holds it. The indicator then slides over the next frames, which reports
 *   nothing more.
 * Nothing is drawn or reported for a NULL @selected or @labels, or a @count of
 * zero or less.
 */
iui_value_result iui_tabs(iui_context *ctx,
                          int *selected,
                          int count,
                          const char *const *labels,
                          const char *const *icons,
                          iui_tab_style_t style);

/* MD3 type scale roles for iui_text_styled() */
typedef enum iui_text_style {
    IUI_TEXT_HEADLINE_SMALL, /* 24px */
    IUI_TEXT_TITLE_LARGE,    /* 22px */
    IUI_TEXT_TITLE_MEDIUM,   /* 16px */
    IUI_TEXT_TITLE_SMALL,    /* 14px */
    IUI_TEXT_BODY_LARGE,     /* 16px */
    IUI_TEXT_BODY_MEDIUM,    /* 14px */
    IUI_TEXT_BODY_SMALL,     /* 12px */
    IUI_TEXT_LABEL_LARGE,    /* 14px */
    IUI_TEXT_LABEL_MEDIUM,   /* 12px */
    IUI_TEXT_LABEL_SMALL,    /* 11px */
} iui_text_style_t;

/* Formatted text in an MD3 type scale role
 *
 * Draws at the role's size from the context typography scale and moves the
 * layout down by 1.2x that size. Without CONFIG_FEATURE_TYPOGRAPHY it draws
 * like iui_text() at the context font size and leaves the layout in place.
 *
 * Usage:
 *   iui_text_styled(ctx, IUI_TEXT_TITLE_LARGE, IUI_ALIGN_LEFT, "Settings");
 *   iui_text_styled(ctx, IUI_TEXT_BODY_SMALL, IUI_ALIGN_LEFT, "%d items", n);
 */
void iui_text_styled(iui_context *ctx,
                     iui_text_style_t style,
                     iui_text_alignment_t alignment,
                     const char *string,
                     ...);

/* MD3 TextField
 *
 * Filled or outlined single-line text input with optional leading/trailing
 * icons, placeholder, password masking, read-only and disabled states.
 *
 * Editing: UTF-8 aware typing, Backspace/Delete, arrows (Ctrl skips words,
 * Shift extends the selection), Home/End, click to place the caret, drag to
 * select, double-click selects a word and triple-click selects all. Text wider
 * than the field scrolls to keep the caret visible. Selected text is drawn with
 * a primary highlight (40% opacity focused, 20% unfocused).
 *
 * The field spans the layout width and is 56dp tall; the layout then moves down
 * past it and the padding, so consecutive fields do not overlap.
 *
 * @state: per-field editing state kept by the caller across frames;
 *           zero-initialize it (iui_edit_state state = {0};)
 * @options: style and behavior (NULL = filled, no icons)
 *
 * Usage:
 *   static char buffer[64];
 *   static iui_edit_state edit;
 *   iui_textfield_options opts = {
 *       .style = IUI_TEXTFIELD_OUTLINED,
 *       .placeholder = "Search...",
 *       .leading_icon = IUI_TEXTFIELD_ICON_SEARCH,
 *       .trailing_icon = IUI_TEXTFIELD_ICON_CLEAR,
 *   };
 *   iui_value_result res =
 *       iui_textfield(ctx, buffer, sizeof(buffer), &edit, &opts);
 *   if (edit.trailing_icon_clicked) buffer[0] = '\0';  // clear on X click
 *   if (res.committed) submit(buffer);                  // Enter
 *
 * Returns an iui_value_result, which keeps editing and submitting apart:
 * - changed: the text was edited this frame (typing or deleting); moving the
 *   caret or selecting does not change it, and neither does typing a character
 *   over a selection that holds that character;
 * - committed: Enter was pressed in the field while it was being edited, with
 *   or without a change; a field that is read-only or disabled never commits;
 * - activated: a press landed in the field's text area (not on one of its
 *   icons), or Enter was pressed in it while it could be edited; it is also
 *   true on the frame of each commit.
 * The icon clicks are not in the result: iui_textfield() sets
 * @state->leading_icon_clicked and @state->trailing_icon_clicked on every call,
 * true only on the frame of the click. A disabled field reports nothing.
 */
iui_value_result iui_textfield(iui_context *ctx,
                               char *buffer,
                               size_t size,
                               iui_edit_state *state,
                               const iui_textfield_options *options);

/* Switch (Toggle) with Icons
 *
 * @value: the on/off state, flipped when the switch is toggled
 *
 * Returns an iui_value_result: a click, or Enter while focused, flips the state
 * and reports changed, committed and activated together. Draws nothing and
 * reports nothing when @label or @value is NULL.
 */
iui_value_result iui_switch(iui_context *ctx,
                            const char *label,
                            bool *value,
                            const char *on_icon,   /* optional: "check" glyph */
                            const char *off_icon); /* optional: "x" glyph */

/* Card container: draws the card at an absolute position and moves the layout
 * inside its padding for the card content. There is no end call: the layout
 * stays inside the card until the caller moves it.
 */
void iui_card_begin(iui_context *ctx,
                    float x,
                    float y,
                    float w,
                    float h,
                    iui_card_style_t style);

/* Progress Indicators */
void iui_progress_linear(iui_context *ctx,
                         float value,
                         float max,
                         bool indeterminate);

/* Circular progress indicator @size tall, centered in the layout row. Needs
 * vector primitives, else boxes draw it coarsely; a @size too small for the 2dp
 * stroke (4 or less) only advances the layout.
 */
void iui_progress_circular(iui_context *ctx,
                           float value,
                           float max,
                           float size,
                           bool indeterminate);

/* Loading indicator (Material 3 Expressive): a shape that turns and changes
 * form while work of unknown length is pending, in a 48dp cell centered in the
 * layout row. It is the short-wait indicator; use the progress indicators for a
 * known fraction or a long wait. The form runs on the same clock as the
 * indeterminate progress indicators and is drawn from filled circles.
 */
typedef struct {
    bool contained; /* draw it on a primary container disc */
} iui_loading_options;

/* Draws the indicator and moves the layout below it. @options may be NULL for
 * the uncontained default.
 */
void iui_loading_indicator(iui_context *ctx,
                           const iui_loading_options *options);

/* Snackbar Component
 *
 * Timed notification at bottom of screen with optional action button. Uses MD3
 * inverse colors for contrast against both light and dark themes
 *
 * Usage:
 *   static iui_snackbar_state snackbar = {0};
 *   iui_overlay_opts_t o = {.kind = IUI_OVERLAY_SNACKBAR, .state = &snackbar,
 *                           .screen_w = screen_width,
 *                           .screen_h = screen_height};
 *   if (some_event) {
 *       o.message = "Item deleted";
 *       o.buttons = "Undo";
 *       o.duration = 4.f;
 *       iui_overlay_open(ctx, &o);
 *   }
 *   if (iui_overlay_begin(ctx, &o))
 *       handle_undo_action();
 */


/* Tooltip
 *
 * Reference: https://m3.material.io/components/tooltips
 *
 * Plain tooltips display brief labels for UI elements on hover. A tooltip
 * anchors to the row at the current layout position, normally the widget just
 * drawn in the same grid cell or row, and shows only while that row is hovered.
 *
 * Usage:
 *   iui_button(ctx, &(iui_button_options) {.label = "Save"});
 *   iui_tooltip(ctx, "Save document");
 *
 * Rich tooltips support title, message, and optional action button. A rich
 * tooltip stays open while the pointer moves from its anchor onto it, so the
 * action can be clicked.
 */

/* Display a plain tooltip near the current layout position
 * @ctx: current UI context
 * @text: tooltip text to display
 */
void iui_tooltip(iui_context *ctx, const char *text);

/* Display a rich tooltip with title, body text, and optional action
 * @ctx: current UI context
 * @title: tooltip title (can be NULL)
 * @text: tooltip body text
 * @action: action button label (can be NULL)
 *
 * Returns true if action button was clicked
 */
bool iui_tooltip_rich(iui_context *ctx,
                      const char *title,
                      const char *text,
                      const char *action);

/* Badge
 *
 * Reference: https://m3.material.io/components/badges
 *
 * Badges show notifications, counts, or status information on icons/buttons.
 *
 * Usage:
 *   // After drawing an icon at (x, y):
 *   iui_badge_dot(ctx, icon_x + icon_w, icon_y);           // notification dot
 *   iui_badge_number(ctx, icon_x + icon_w, icon_y, 5, 99); // count badge "5"
 */

/* Display a small notification dot badge at the anchor position
 * @ctx: current UI context
 * @anchor_x: x position of anchor (typically top-right of icon)
 * @anchor_y: y position of anchor
 */
void iui_badge_dot(iui_context *ctx, float anchor_x, float anchor_y);

/* Display a numbered badge at the anchor position
 * @ctx: current UI context
 * @anchor_x: x position of anchor
 * @anchor_y: y position of anchor
 * @count: number to display
 * @max_count: maximum before showing "99+" (0 = no limit)
 */
void iui_badge_number(iui_context *ctx,
                      float anchor_x,
                      float anchor_y,
                      int count,
                      int max_count);

/* Banner
 *
 * Reference: https://m3.material.io/components/banners
 *
 * Banners display important messages at the top of a screen with actions.
 *
 * Usage:
 *   static bool show_banner = true;
 *   iui_banner_options opts = {
 *       .message = "Network connection lost",
 *       .action1 = "Retry",
 *       .action2 = "Dismiss",
 *       .icon = "wifi_off",
 *   };
 *   int result = iui_banner(ctx, &opts);
 *   if (result == 1) retry_connection();
 *   if (result == 2) show_banner = false;
 */

/* Banner configuration options */
typedef struct {
    const char *message; /* required: banner message text */
    const char *action1; /* primary action button label (can be NULL) */
    const char *action2; /* secondary action button label (can be NULL) */
    const char *icon;    /* leading icon name (can be NULL) */
} iui_banner_options;

/* Display a banner at the top of the current layout
 * @ctx: current UI context
 * @options: banner configuration
 *
 * Returns 0 if no action, 1 if action1 clicked, 2 if action2 clicked
 */
int iui_banner(iui_context *ctx, const iui_banner_options *options);

/* Data Table
 *
 * Reference: https://m3.material.io/components/data-tables
 *
 * Data tables display sets of data in a tabular format: IUI_LAYOUT_TABLE of
 * iui_layout_begin(). The iui_table_state is the caller's, so several tables
 * can be drawn in a frame, each with a state of its own. Sorting and selection,
 * if needed, are application state.
 */

/* Scrollable Container
 *
 * Creates a scrollable viewport using the existing clip stack. Content rendered
 * between begin/end is clipped and offset by scroll position.
 *
 * Usage:
 *   static iui_scroll_state scroll = {0};
 *   iui_scroll_begin(ctx, &scroll, 200, 300, NULL);  // 200x300 viewport
 *   for (int i = 0; i < 50; i++) {
 *       iui_text(ctx, IUI_ALIGN_LEFT, "Item %d", i);
 *       iui_newline(ctx);
 *   }
 *   iui_scroll_end(ctx, &scroll);  // measures content, renders scrollbar
 *
 * Mouse wheel input (IUI_INPUT_SCROLL) adjusts scroll_y automatically. For
 * momentum scrolling, keep a velocity in the application and call
 * iui_scroll_by() each frame.
 */

/* Begin a scrollable region with the given viewport size
 *
 * Returns true if the region began, and writes its viewport (the content
 * bounds, for drawing a scrollbar or other purposes) to @viewport if that is
 * not NULL. A viewport with no height (or no width, when the layout has none
 * left) is not rejected: it begins, returns true with that side zero, clips
 * everything, and needs its iui_scroll_end().
 *
 * A nested begin, a view_w wider than the layout, or a full clip stack begins
 * nothing: it returns false, writes an empty rect, and leaves the scroll state,
 * the wheel input and the layout as they were. The first two set
 * IUI_ERR_MISUSE, the last IUI_ERR_CAPACITY; the status is kept for the frame,
 * so test the call's own result. Call iui_scroll_end() after every begin that
 * returned true: after a rejected nested begin on the same state,
 * iui_scroll_end() ends the outer region (a different state is ignored and
 * returns false).
 */
bool iui_scroll_begin(iui_context *ctx,
                      iui_scroll_state *state,
                      float view_w,
                      float view_h,
                      iui_rect_t *viewport);

/* End the scrollable region; measures content size and renders optional
 * scrollbar.
 * Returns true if content is larger than viewport (scrolling is active)
 */
bool iui_scroll_end(iui_context *ctx, iui_scroll_state *state);

/* Scroll by a delta amount (for mouse wheel, touch drag, momentum) */
void iui_scroll_by(iui_scroll_state *state, float dx, float dy);

/* Scroll to an absolute position */
void iui_scroll_to(iui_scroll_state *state, float x, float y);

/* List Component
 *
 * Continuous, vertical index of text and images for content display
 *
 * Reference: https://m3.material.io/components/lists
 *
 * Usage:
 *   for (int i = 0; i < item_count; i++) {
 *       iui_list_item_options item = {
 *           .type = IUI_LIST_TWO_LINE,
 *           .headline = items[i].name,
 *           .supporting = items[i].description,
 *           .leading_type = IUI_LIST_LEADING_ICON,
 *           .leading_icon = items[i].icon,
 *           .trailing_type = IUI_LIST_TRAILING_TEXT,
 *           .trailing_text = items[i].date,
 *           .show_divider = (i < item_count - 1),
 *       };
 *       if (iui_list_item(ctx, &item))
 *           handle_item_click(i);
 *   }
 *
 * Simple one-line list:
 *   if (iui_list_item(ctx, &(iui_list_item_options) {.headline = "Settings"}))
 *       open_settings();
 */

/* Render a list item
 * @ctx: current UI context
 * @item: list item configuration, including its type (one to three lines)
 *
 * Returns true if item was clicked (for navigation/selection)
 */
bool iui_list_item(iui_context *ctx, const iui_list_item_options *item);

/* List divider (inset by 16dp from left) */
void iui_list_divider(iui_context *ctx);

/* Navigation
 *
 * One lifecycle for the navigation bars and panels:
 *
 *   iui_nav_begin()  place it and start drawing
 *   iui_nav_item()   add a destination, and for some kinds a FAB or divider
 *   iui_nav_end()    finish drawing
 *
 * The caller owns the kind's state structure and passes it in @state; the kind
 * says which one. A drawer is opened and closed with IUI_OVERLAY_NAV_DRAWER
 * (see iui_overlay_open()) and is modal or standard by its state's @modal flag.
 *
 *   kind                 state                     size is
 *   IUI_NAV_RAIL         iui_nav_rail_state        height (typically the
 *                                                  screen height)
 *   IUI_NAV_BAR          iui_nav_bar_state         width; each item is
 *                                                  @size / @total_items wide
 *   IUI_NAV_DRAWER       iui_nav_drawer_state      height
 *   IUI_NAV_BOTTOM_APP_BAR  iui_bottom_app_bar_state  width
 *   IUI_NAV_TOOLBAR      iui_toolbar_state         width; @total_items is the
 *                                                  number of actions
 *
 * Reference: https://m3.material.io/components/navigation-rail, navigation-bar,
 * navigation-drawer and bottom-app-bar
 *
 * Usage:
 *   static iui_nav_rail_state rail = {0};
 *   iui_nav_opts_t nav = {.kind = IUI_NAV_RAIL, .state = &rail,
 *                         .size = screen_height};
 *   iui_nav_begin(ctx, &nav);
 *   if (iui_nav_item(ctx, &nav,
 *                    &(iui_nav_item_t) {.type = IUI_NAV_ITEM_FAB,
 *                                       .icon = "add"}))
 *       handle_fab_click();
 *   if (iui_nav_item(ctx, &nav,
 *                    &(iui_nav_item_t) {.icon = "home", .label = "Home",
 *                                       .index = 0}))
 *       current_view = VIEW_HOME;
 *   iui_nav_end(ctx, &nav);
 *
 * A drawer draws only while open or animating, so guard its items:
 *   if (iui_nav_begin(ctx, &nav)) {
 *       ...items...
 *       iui_nav_end(ctx, &nav);
 *   }
 */
typedef enum {
    IUI_NAV_RAIL,           /* vertical, for medium-to-large screens */
    IUI_NAV_BAR,            /* horizontal, at the bottom of mobile screens */
    IUI_NAV_DRAWER,         /* side panel for larger screens */
    IUI_NAV_BOTTOM_APP_BAR, /* key actions at the bottom of mobile screens */
    IUI_NAV_TOOLBAR,        /* docked or floating bar of action icons */
} iui_nav_kind_t;

typedef struct {
    iui_nav_kind_t kind;
    void *state;     /* the kind's state structure */
    float x, y;      /* position of the bar or panel */
    float size;      /* height or width, by kind (see above) */
    int total_items; /* BAR: expected items (3-5 typical); TOOLBAR: actions */
} iui_nav_opts_t;

typedef enum {
    /* A destination (an action icon in the bottom app bar). A drawer, rail and
     * bar mark the one whose index is the state's selected item.
     */
    IUI_NAV_ITEM_DESTINATION,

    /* A FAB. The rail keeps room for it above the items (16dp + FAB + 16dp)
     * whether or not it is drawn, so the items do not move when a FAB comes or
     * goes; the bottom app bar draws it at the right.
     */
    IUI_NAV_ITEM_FAB,
    /* A drawer section divider, placed after the items added so far */
    IUI_NAV_ITEM_DIVIDER,

    /* A toolbar's last action: three dots that toggle the state's
     * @overflow_open, for the caller to show a menu (count it in total_items)
     */
    IUI_NAV_ITEM_OVERFLOW,
} iui_nav_item_type_t;

typedef struct {
    iui_nav_item_type_t type;
    const char *icon;        /* icon name (from icon set) */
    const char *label;       /* text label, below the icon or beside it when the
                              * rail is expanded; unused by the bottom app bar
                              */
    int index;               /* item index for selection tracking */
    iui_fab_size_t fab_size; /* FAB in the bottom app bar */
} iui_nav_item_t;

/* Begin a navigation component.
 *
 * Returns true if it should be rendered; only a drawer returns false, when it
 * is neither open nor animating. Then skip its items and do not call
 * iui_nav_end().
 */
bool iui_nav_begin(iui_context *ctx, const iui_nav_opts_t *nav);

/* Add an item.
 *
 * Returns true if it was clicked; dividers are not interactive. An item type
 * that the kind does not have is ignored and returns false.
 */
bool iui_nav_item(iui_context *ctx,
                  const iui_nav_opts_t *nav,
                  const iui_nav_item_t *item);

/* End navigation rendering */
void iui_nav_end(iui_context *ctx, const iui_nav_opts_t *nav);

/* MD3 Side Sheet: open, draw and close it with IUI_OVERLAY_SIDE_SHEET */

/* MD3 Carousel */
void iui_carousel_begin(iui_context *ctx,
                        iui_carousel_state *state,
                        float width,
                        float height);
bool iui_carousel_item(iui_context *ctx,
                       iui_carousel_state *state,
                       const char *image_label,
                       const char *title);
void iui_carousel_end(iui_context *ctx, iui_carousel_state *state);

/* Bottom Sheet
 *
 * Surfaces containing supplementary content anchored to the bottom of screen
 *
 * Reference: https://m3.material.io/components/bottom-sheets
 *
 * Types:
 * - Standard: coexists with screen content, non-blocking
 * - Modal: blocks interaction with rest of screen
 *
 * Usage:
 *   static iui_bottom_sheet_state sheet = {.height = 300.f};
 *   iui_overlay_opts_t o = {.kind = IUI_OVERLAY_BOTTOM_SHEET,
 *                           .state = &sheet, .screen_w = screen_width,
 *                           .screen_h = screen_height};
 *   if (show_clicked)
 *       iui_overlay_open(ctx, &o);
 *   if (iui_overlay_begin(ctx, &o)) {
 *       // Sheet content
 *       iui_text(ctx, IUI_ALIGN_LEFT, "Sheet content");
 *       iui_overlay_end(ctx, &o);
 *   }
 */

/* Bottom sheet state - persistent across frames */
typedef struct {
    bool open;  /* Whether sheet is visible */
    bool modal; /* Modal or standard sheet */
    /* Current height; set it directly when not dragging. A drag that dismisses
     * the sheet restores the height it had before the drag.
     */
    float height;
    float min_height;        /* Minimum draggable height */
    float max_height;        /* Maximum draggable height */
    float anim_progress;     /* Animation progress 0-1 */
    bool dragging;           /* Currently being dragged */
    float drag_start_y;      /* Y position when drag started */
    float drag_start_height; /* Height when drag started */
    int layer_id;            /* internal: input layer ID of a standard sheet */
} iui_bottom_sheet_state;


/* Bottom App Bar
 *
 * Navigation and key actions at bottom of mobile screens
 *
 * Reference: https://m3.material.io/components/bottom-app-bar
 *
 * Draw it with IUI_NAV_BOTTOM_APP_BAR: destination items are action icons on
 * the left, and a FAB item is drawn at the right.
 *
 * Usage:
 *   iui_bottom_app_bar_state bar = {0};
 *   iui_nav_opts_t nav = {.kind = IUI_NAV_BOTTOM_APP_BAR, .state = &bar,
 *                         .y = screen_height - IUI_BOTTOM_APP_BAR_HEIGHT,
 *                         .size = screen_width};
 *   iui_nav_begin(ctx, &nav);
 *   if (iui_nav_item(ctx, &nav, &(iui_nav_item_t) {.icon = "search"}))
 *       handle_search();
 *   if (iui_nav_item(ctx, &nav, &(iui_nav_item_t) {.icon = "delete"}))
 *       handle_delete();
 *   if (iui_nav_item(ctx, &nav,
 *                    &(iui_nav_item_t) {.type = IUI_NAV_ITEM_FAB,
 *                                       .icon = "add",
 *                                       .fab_size = IUI_FAB_STANDARD}))
 *       handle_add();
 *   iui_nav_end(ctx, &nav);
 */

/* Bottom app bar state */
typedef struct {
    float x, y, width;
    int action_count;
    bool clipped; /* internal: begin pushed a clip rect */
} iui_bottom_app_bar_state;

/* Toolbar
 *
 * Reference: https://m3.material.io/components/toolbars
 *
 * A 64dp bar of action icons, drawn with IUI_NAV_TOOLBAR; destination items are
 * its actions, and a FAB or divider item is ignored. Each action takes keyboard
 * focus in the order it is declared (Tab, Shift+Tab) and is pressed by Enter or
 * Space; its name in the focus table is its label, else its icon. An item with
 * a @label shows it under the icon, in the cell of the action: a docked toolbar
 * with @total_items set has cells of up to 80dp, a floating or packed one (or
 * many actions) cuts the label at 48 to 52dp. An IUI_NAV_ITEM_OVERFLOW item,
 * declared last, is a three-dot action that toggles @overflow_open; the library
 * never clears it. While it is set the caller opens an IUI_OVERLAY_MENU at
 * (@overflow_x, @overflow_y, set once the item is declared) with the actions
 * that did not fit, and clears it when the menu closes. Set @vibrant for the
 * vibrant scheme: a primary_container bar with on_primary_container actions,
 * instead of surface_container and on_surface_variant. Set @floating before the
 * first frame (or between frames) and keep the structure zeroed otherwise:
 *
 *   DOCKED    the bar spans @size from @x, square cornered and flat; with
 *             @total_items set, the actions sit in equal cells (48 to 80dp
 *             wide) centered across it, else they start 16dp from the left
 *   FLOATING  a fully round pill with a shadow, as wide as its
 *             @total_items actions (set it, or the pill is empty), centered
 *             within @size from @x
 *
 * Usage:
 *   static iui_toolbar_state tools = {.floating = true};
 *   iui_nav_opts_t nav = {.kind = IUI_NAV_TOOLBAR, .state = &tools,
 *                         .x = 0, .y = screen_height - 96, .size = screen_width,
 *                         .total_items = 3};
 *   iui_nav_begin(ctx, &nav);
 *   if (iui_nav_item(ctx, &nav, &(iui_nav_item_t) {.icon = "edit"}))
 *       handle_edit();
 *   iui_nav_item(ctx, &nav, &(iui_nav_item_t) {.icon = "share"});
 *   iui_nav_item(ctx, &nav, &(iui_nav_item_t) {.icon = "delete"});
 *   iui_nav_end(ctx, &nav);
 */
typedef struct {
    bool floating; /* a floating toolbar, else a docked one */
    bool
        overflow_open; /* toggled by the overflow action; the caller clears it */
    bool vibrant; /* primary_container bar and on_primary_container actions */

    /* Set by iui_nav_begin() */
    float x, y, cell; /* first action's cell, and the distance between cells */
    int action_count;
    float overflow_x, overflow_y; /* below the overflow action, at its left */
    bool clipped;                 /* internal: begin pushed a clip rect */
    iui_rect_t bar;               /* internal: the bar's own rectangle */
} iui_toolbar_state;


/* Menu Component (IUI_OVERLAY_MENU)
 *
 * Vertical dropdown menu with support for icons, shortcuts, dividers, and
 * disabled items Uses modal blocking internally for outside-click-to-close
 * behavior. Open it at (x, y), typically below the trigger button. The menu is
 * as wide as its widest item (icons, label and trailing text), between the min
 * and max widths of iui_menu_options. Like its height, the width is measured
 * while the items are drawn and applies from the next frame on. Closing it
 * releases its modal at the next begin, or at the end of the next frame if the
 * menu is no longer drawn.
 *
 * Usage:
 *   static iui_menu_state menu = {0};
 *   iui_overlay_opts_t o = {.kind = IUI_OVERLAY_MENU, .state = &menu};
 *   if (iui_button(ctx, &(iui_button_options) {.label = "File"})) {
 *       o.x = button_x;
 *       o.y = button_y + button_h;
 *       iui_overlay_open(ctx, &o);
 *   }
 *   if (iui_overlay_begin(ctx, &o)) {  // o.menu NULL = default options
 *       if (iui_overlay_item(ctx, &o,
 *                            &(iui_overlay_item_t) {.text = "New",
 *                                                   .trailing_text =
 * "Ctrl+N"})) handle_new(); iui_overlay_item(ctx, &o, &(iui_overlay_item_t)
 * {.is_divider = true}); if (iui_overlay_item(ctx, &o, &(iui_overlay_item_t)
 * {.text = "Exit"})) handle_exit(); iui_overlay_end(ctx, &o); // handles
 * outside-click-to-close
 *   }
 */


/* Dialog Component
 *
 * Pre-built dialog widget for alerts, confirmations, and simple user choices.
 * Auto-sizes based on content (IUI_DIALOG_MIN_WIDTH to IUI_DIALOG_MAX_WIDTH,
 * 280dp to 560dp by default). Uses modal blocking internally and elevation_3
 * shadow
 *
 * Open it with a title, a message and semicolon-separated button labels ("OK",
 * "Yes;No", "Save;Discard;Cancel"). Its begin call returns the clicked button
 * index (0-N), or -1 if no button was clicked yet; close the dialog after
 * handling the click.
 *
 * Usage:
 *   static iui_dialog_state dialog = {0};
 *   iui_overlay_opts_t o = {.kind = IUI_OVERLAY_DIALOG, .state = &dialog,
 *                           .screen_w = screen_width,
 *                           .screen_h = screen_height};
 *   if (some_trigger) {
 *       o.title = "Confirm";
 *       o.message = "Delete this item?";
 *       o.buttons = "Cancel;Delete";
 *       iui_overlay_open(ctx, &o);
 *   }
 *   int result = iui_overlay_begin(ctx, &o);
 *   if (result >= 0) {
 *       if (result == 1) handle_delete();  // "Delete" clicked
 *       iui_overlay_close(ctx, &o);
 *   }
 */

/* MD3 Full-Screen Dialog Component
 *
 * Reference: https://m3.material.io/components/dialogs
 *
 * Modal dialog covering the entire screen for immersive tasks
 *
 * Features:
 * - Full screen coverage with surface background
 * - Top app bar header with close (X) icon and title
 * - Optional action buttons in header (max 2)
 * - Content area for custom widgets: between begin and end, widgets lay out
 *   below the header as in a window of their own, whether or not the dialog
 *   is begun inside a window; end restores the caller's window and layout.
 *   Only one full-screen dialog can render content at a time; begin returns
 *   false (and blocks nothing) for one begun while another is rendering.
 *
 * Dimensions (MD3):
 * - Header height: 56dp
 * - Close icon: 24dp with 48dp touch target
 * - Action buttons in header area
 *
 * Colors (MD3):
 * - Container: surface
 * - Header: surface (no elevation)
 * - Title: on_surface
 * - Icons: on_surface_variant
 *
 * Close icon click automatically closes the dialog. Items are action buttons
 * added to the header (max 2, rightmost is primary); an item returns true when
 * clicked.
 *
 * Usage:
 *   static iui_fullscreen_dialog_state dialog = {0};
 *   iui_overlay_opts_t o = {.kind = IUI_OVERLAY_FULLSCREEN_DIALOG,
 *                           .state = &dialog, .title = "Edit Profile",
 *                           .screen_w = screen_w, .screen_h = screen_h};
 *   if (trigger)
 *       iui_overlay_open(ctx, &o);
 *   if (iui_overlay_begin(ctx, &o)) {
 *       if (iui_overlay_item(ctx, &o, &(iui_overlay_item_t) {.text = "Save"}))
 *           handle_save();
 *       // ... render content widgets ...
 *       iui_overlay_end(ctx, &o);
 *   }
 */

/* MD3 Search View Component
 *
 * Reference: https://m3.material.io/components/search
 *
 * Full-screen modal search experience with suggestions
 *
 * Features:
 * - Full screen modal overlay
 * - Search input field in header with back arrow
 * - Suggestion list below search field
 * - Clear button when query is non-empty
 *
 * Dimensions (MD3):
 * - Header height: 72dp
 * - Suggestion item: 56dp height
 * - Icon size: 24dp
 *
 * Colors (MD3):
 * - Container: surface
 * - Search field: surface_container_high
 * - Suggestion text: on_surface
 * - Icons: on_surface_variant
 *
 * Back arrow click automatically closes the search view. The query text is
 * stored in search->query. Items are suggestions (an icon and a text); an item
 * returns true when clicked.
 *
 * Usage:
 *   static iui_search_view_state search = {0};
 *   iui_overlay_opts_t o = {.kind = IUI_OVERLAY_SEARCH_VIEW, .state = &search,
 *                           .placeholder = "Search...",
 *                           .screen_w = screen_w, .screen_h = screen_h};
 *   if (search_trigger)
 *       iui_overlay_open(ctx, &o);
 *   if (iui_overlay_begin(ctx, &o)) {
 *       if (iui_overlay_item(ctx, &o,
 *                            &(iui_overlay_item_t) {.leading_icon = "search",
 *                                                   .text = "Recent Item 1"}))
 *           handle_suggestion(0);
 *       iui_overlay_end(ctx, &o);
 *   }
 */


/* MD3 Exposed Dropdown Menu Component
 *
 * Reference: https://m3.material.io/components/menus
 *
 * Text field that reveals a menu of selectable options
 *
 * Features:
 * - TextField-style container with dropdown arrow
 * - Floating label support
 * - Menu appears below field when clicked; lists taller than 280dp scroll
 *   with the mouse wheel
 * - Selected option shown in field
 * - Helper text support
 *
 * Each dropdown is identified by its selected_index pointer, so give every
 * dropdown its own int. The open menu is a modal; it closes when an option is
 * picked, on a click outside, or when the dropdown stops being drawn.
 *
 * Dimensions (MD3):
 * - Field height: 56dp (same as TextField)
 * - Menu item height: 48dp
 * - Corner radius: 4dp (top only when menu open)
 *
 * Colors (MD3):
 * - Container: surface_container_highest
 * - Label: on_surface_variant (floating when focused)
 * - Selected text: on_surface
 * - Menu: surface_container
 *
 * Usage:
 *   static int selected = 0;
 *   const char *options[] = {"Option 1", "Option 2", "Option 3"};
 *   iui_dropdown_options opts = {
 *       .options = options,
 *       .option_count = 3,
 *       .selected_index = &selected,
 *       .label = "Choose",
 *   };
 *   if (iui_dropdown(ctx, &opts).changed)
 *       printf("Selected: %s\n", options[selected]);
 */

/* Exposed dropdown menu
 *
 * The selection is the int behind options->selected_index, which the widget
 * reads and writes; it is left alone unless another option is picked, and an
 * index outside the options is brought onto them and reported as changed alone
 * (not committed, and not at all while the dropdown is disabled).
 *
 * Returns an iui_value_result:
 * - activated: the field was pressed (opening or closing the menu), or an
 *   option was picked, the chosen one again included;
 * - changed and committed, together: another option was picked. The menu
 *   closes on a pick, so a choice is a change in one step.
 *
 * Placement: the menu opens below the field and takes its height in the layout,
 * so the widgets after the dropdown move down while it is open and none is
 * drawn over it. Widgets are drawn in call order and there is no deferred
 * overlay pass, so a menu that cannot be drawn last opens above the field
 * instead: when the visible area (a scroll area or window clip) ends before the
 * menu does and has more room above, or when the field is in a grid, whose next
 * row would cover a menu below. An upward menu is as tall as the room above it
 * (the wheel scrolls the rest), takes no layout height and leaves the helper
 * text visible. Put a dropdown in a grid row that has room above it for the
 * menu, or outside the grid.
 */
iui_value_result iui_dropdown(iui_context *ctx,
                              const iui_dropdown_options *options);

/* MD3 Date Picker Component
 *
 * Modal calendar picker for selecting dates
 *
 * Reference: https://m3.material.io/components/date-pickers
 *
 * Features:
 * - Calendar grid with 7 columns (Sun-Sat) and up to 6 rows
 * - Month/year navigation with arrow buttons
 * - Today indicator and selected date highlight
 * - Cancel/OK confirmation buttons
 *
 * Dimensions (MD3):
 * - Day cell: 48dp touch target
 * - Dialog width: 336dp (7 * 48dp)
 * - Header height: 56dp with month/year display
 *
 * Colors (MD3):
 * - Container: surface_container_high
 * - Selected day: primary circle
 * - Today: primary outline
 * - Weekday labels: on_surface_variant
 *
 * Open it with an initial year (4 digits), month (1-12) and day (1-31). Its
 * begin call returns true when the user confirmed (picker.confirmed is set);
 * close it to dismiss, or read picker.year/month/day for the result.
 *
 * Usage:
 *   static iui_date_picker_state picker = {0};
 *   iui_overlay_opts_t o = {.kind = IUI_OVERLAY_DATE_PICKER, .state = &picker,
 *                           .year = 2025, .month = 1, .day = 15,
 *                           .screen_w = screen_w, .screen_h = screen_h};
 *   if (button_clicked)
 *       iui_overlay_open(ctx, &o);  // Jan 15, 2025
 *   if (iui_overlay_begin(ctx, &o)) {
 *       printf("Selected: %d-%02d-%02d\n", picker.year, picker.month,
 *              picker.day);
 *   }
 */

/* MD3 Time Picker Component
 *
 * Modal clock dial picker for selecting time
 *
 * Reference: https://m3.material.io/components/time-pickers
 *
 * Features:
 * - Clock dial with hour/minute selection
 * - Visual selector hand from center to selected value
 * - 12H (with AM/PM toggle) or 24H format; the 24H hour dial has an outer
 *   ring with 12 and 1-11 and an inner ring with 00 and 13-23
 * - Two-step selection: hour first, then minute
 * - Cancel/OK confirmation buttons
 *
 * Dimensions (MD3):
 * - Clock dial: 256dp diameter
 * - Center dot: 8dp
 * - Selector: 40dp target area
 * - Header height: 80dp with time display
 *
 * Colors (MD3):
 * - Container: surface_container_high
 * - Dial: surface_container_highest
 * - Selected number: on_primary with primary circle
 * - Selector hand: primary
 * - AM/PM toggle: tertiary_container (selected)
 *
 * Open it with an initial hour (0-23, converted for 12H display if needed),
 * minute (0-59) and use_24h (true for 24H format, false for 12H with AM/PM).
 * Its begin call returns true on the frame the user confirmed (picker.confirmed
 * is set and picker.hour is 0-23 in either format). While open, picker.hour
 * holds the displayed hour, 1-12 with picker.is_pm in 12H format.
 *
 * Usage:
 *   static iui_time_picker_state picker = {0};
 *   iui_overlay_opts_t o = {.kind = IUI_OVERLAY_TIME_PICKER, .state = &picker,
 *                           .hour = 14, .minute = 30, .use_24h = false,
 *                           .screen_w = screen_w, .screen_h = screen_h};
 *   if (button_clicked)
 *       iui_overlay_open(ctx, &o);  // 2:30 PM, 12H format
 *   if (iui_overlay_begin(ctx, &o)) {
 *       // Confirmed time is always reported in 24H form (hour 0-23)
 *       printf("Selected: %02d:%02d\n", picker.hour, picker.minute);
 *   }
 */


/* MD3 Search Bar Component
 *
 * Reference: https://m3.material.io/components/search
 *
 * Persistent search input field with MD3 styling
 *
 * Features:
 * - Pill-shaped container with full-round corners (28dp radius)
 * - Leading search icon (24dp)
 * - Trailing clear icon (appears when text is non-empty)
 * - Surface container high background color
 * - Placeholder text support
 *
 * Dimensions (MD3):
 * - Height: 56dp
 * - Corner radius: 28dp (full round)
 * - Icon size: 24dp
 * - Horizontal padding: 16dp
 *
 * Colors (MD3):
 * - Container: surface_container_high
 * - Icon: on_surface_variant
 * - Text: on_surface
 * - Placeholder: on_surface_variant
 *
 * Usage:
 *   static char search_text[256] = "";
 *   static size_t search_cursor = 0;
 *   iui_search_bar_options opts = {.placeholder = "Search..."};
 *   if (iui_search_bar(ui, search_text, sizeof(search_text), &search_cursor,
 *                      &opts)
 *           .committed) {
 *       // User pressed Enter
 *       handle_search(search_text);
 *   }
 *
 * Note: Search bars participate in layout (occupy full layout width).
 */

/* Search Bar options (all optional) */
typedef struct {
    const char *placeholder;  /* text shown when the buffer is empty */
    const char *leading_icon; /* NULL = "search" */
    /* NULL = clear icon, shown only with text. A custom icon (e.g. "mic") is
     * always shown and reports activated instead of clearing.
     */
    const char *trailing_icon;
} iui_search_bar_options;

/* Search Bar
 * @buffer: user-provided buffer holding a NUL-terminated string; if no
 *           terminator lies within @size bytes, the bar is not drawn
 * @size: capacity of the buffer in bytes, terminator included
 * @cursor: pointer to cursor position (updated by the widget)
 * @options: placeholder and icons (NULL = defaults, no placeholder)
 *
 * Returns an iui_value_result:
 * - changed: the text was edited this frame, or the clear icon emptied it;
 * - committed: Enter was pressed while the bar had focus (a submit);
 * - activated: Enter was pressed while the bar had focus, or the trailing icon
 *   was clicked. A click on the clear icon reports changed and activated (the
 *   buffer is emptied; it is not a submit), and one on a custom @trailing_icon
 *   activated alone (the text is kept). A press on the bar itself only focuses
 *   it and reports nothing. The icon click takes the frame: keys are not
 *   applied on it.
 */
iui_value_result iui_search_bar(iui_context *ctx,
                                char *buffer,
                                size_t size,
                                size_t *cursor,
                                const iui_search_bar_options *options);

/* MD3 Chip Component
 *
 * Reference: https://m3.material.io/components/chips
 *
 * Compact interactive elements for filters, selections, and actions
 *
 * Variants:
 * - Assist chip: Contextual actions (no state, icon optional)
 * - Filter chip: Selection from options (toggleable, checkmark when selected)
 * - Input chip: User-entered information (removable with trailing X)
 * - Suggestion chip: Dynamic suggestions (no state, icon optional)
 *
 * Dimensions (MD3):
 * - Height: 32dp
 * - Corner radius: 8dp (medium shape)
 * - Icon size: 18dp
 * - Horizontal padding: 16dp (8dp with leading icon)
 *
 * Colors (MD3):
 * - Assist: surface_container_low background, on_surface text
 * - Filter unselected: outline border, no fill
 * - Filter selected: secondary_container fill, on_secondary_container text
 * - Input: surface_container_low + outline, on_surface_variant text
 * - Suggestion: surface_container_low, on_surface_variant text
 *
 * State layers follow MD3: hover 8%, focus 12%, pressed 12%
 *
 * Usage:
 *   // Assist chip with icon
 *   if (iui_chip(ctx, "Add event", IUI_CHIP_ASSIST, "add", NULL).activated)
 *       handle_add_event();
 *
 *   // Filter chip (toggleable)
 *   static bool filter_active = false;
 *   if (iui_chip(ctx, "Active", IUI_CHIP_FILTER, NULL, &filter_active).changed)
 *       refresh_list();
 *
 *   // Input chip (removable tag)
 *   bool removed;
 *   iui_chip(ctx, "user@example.com", IUI_CHIP_INPUT, NULL, &removed);
 *   if (removed) remove_tag();
 *
 *   // Suggestion chip
 *   if (iui_chip(ctx, "Try this", IUI_CHIP_SUGGESTION, NULL, NULL).activated)
 *       apply_suggestion();
 *
 * Note: Chips participate in layout and advance the cursor. For horizontal chip
 * rows, use iui_layout_begin() with IUI_DIR_ROW.
 */

typedef enum iui_chip_type {
    IUI_CHIP_ASSIST,     /* contextual action */
    IUI_CHIP_FILTER,     /* toggleable selection, checkmark when selected */
    IUI_CHIP_INPUT,      /* user-entered item with a remove (X) icon */
    IUI_CHIP_SUGGESTION, /* dynamically generated suggestion */
} iui_chip_type_t;

/* Chip
 * @label: chip text
 * @type: chip type
 * @icon: optional leading icon name (see iui_draw_icon), or NULL. A selected
 *         filter chip shows its checkmark instead.
 * @value: per type, or NULL: a filter chip's selection, toggled on click; an
 *         input chip's removed flag, set to whether the remove icon was
 *         clicked this frame. Ignored by assist and suggestion chips.
 *
 * Returns an iui_value_result:
 * - activated: the chip's body was clicked this frame; the remove icon of an
 *   input chip is not the body;
 * - changed and committed, together: a filter chip's @value was toggled by the
 *   click, or an input chip's remove icon was clicked (@value, if given, is
 *   then true, and activated is false).
 *   An assist or suggestion chip, or a filter chip without a @value, has no
 *   value to change and reports only activated, as does a click on an input
 *   chip's body.
 * The input chip's @value is output only: it is set to false on each call and
 * to true on the frame of a remove click.
 */
iui_value_result iui_chip(iui_context *ctx,
                          const char *label,
                          iui_chip_type_t type,
                          const char *icon,
                          bool *value);

/* WCAG Accessibility - Color Contrast Utilities
 *
 * Reference: https://www.w3.org/WAI/WCAG21/Understanding/contrast-minimum.html
 *
 * Contrast thresholds defined in iui-spec.h
 */

/* Calculate relative luminance of a color per WCAG 2.1
 *
 * Color format: 0xAARRGGBB (alpha ignored).
 * Returns luminance value in range [0.0, 1.0].
 *
 * Formula: L = 0.2126*R + 0.7152*G + 0.0722*B (after gamma correction)
 */
float iui_relative_luminance(uint32_t color);

/* Calculate contrast ratio between two colors per WCAG 2.1
 *
 * Returns ratio in range [1.0, 21.0].
 *
 * Formula: (L1 + 0.05) / (L2 + 0.05) where L1 >= L2
 */
float iui_contrast_ratio(uint32_t color1, uint32_t color2);

/* Validate a theme's color accessibility
 *
 * Checks key text/background combinations against WCAG AA.
 * Returns number of failing combinations (0 = all pass)
 */
int iui_theme_validate_contrast(const iui_theme_t *theme);

/* Accessibility - Screen Reader Support
 *
 * Reference: https://m3.material.io/foundations/accessible-design
 *
 * Reference: https://www.w3.org/WAI/ARIA/apg/patterns/
 */

/* Accessibility roles (based on ARIA/MD3 patterns)
 *
 * These map to platform accessibility roles for screen readers
 */
typedef enum iui_a11y_role {
    IUI_A11Y_ROLE_NONE = 0, /* No semantic role (decorative) */
    IUI_A11Y_ROLE_BUTTON,
    IUI_A11Y_ROLE_CHECKBOX,
    IUI_A11Y_ROLE_RADIO,
    IUI_A11Y_ROLE_SWITCH,
    IUI_A11Y_ROLE_SLIDER,
    IUI_A11Y_ROLE_TEXTFIELD,
    IUI_A11Y_ROLE_COMBOBOX,
    IUI_A11Y_ROLE_MENU,
    IUI_A11Y_ROLE_MENUITEM,
    IUI_A11Y_ROLE_TAB,
    IUI_A11Y_ROLE_TABPANEL,
    IUI_A11Y_ROLE_DIALOG,
    IUI_A11Y_ROLE_ALERTDIALOG,
    IUI_A11Y_ROLE_ALERT,
    IUI_A11Y_ROLE_STATUS,
    IUI_A11Y_ROLE_PROGRESSBAR,
    IUI_A11Y_ROLE_LINK,
    IUI_A11Y_ROLE_HEADING,
    IUI_A11Y_ROLE_LIST,
    IUI_A11Y_ROLE_LISTITEM,
    IUI_A11Y_ROLE_IMG,
    IUI_A11Y_ROLE_SEARCH,
    IUI_A11Y_ROLE_SCROLLBAR,
} iui_a11y_role_t;

/* Accessibility state flags (can be combined with bitwise OR)
 *
 * These communicate widget state to screen readers
 */
typedef enum iui_a11y_state {
    IUI_A11Y_STATE_NONE = 0,
    IUI_A11Y_STATE_CHECKED = 1 << 0,   /* Checkbox/switch is on */
    IUI_A11Y_STATE_SELECTED = 1 << 1,  /* Tab/radio/listitem is selected */
    IUI_A11Y_STATE_DISABLED = 1 << 2,  /* Widget is disabled */
    IUI_A11Y_STATE_EXPANDED = 1 << 3,  /* Menu/accordion is expanded */
    IUI_A11Y_STATE_COLLAPSED = 1 << 4, /* Menu/accordion is collapsed */
    IUI_A11Y_STATE_PRESSED = 1 << 5,   /* Toggle button is pressed */
    IUI_A11Y_STATE_FOCUSED = 1 << 6,   /* Has keyboard focus */
    IUI_A11Y_STATE_BUSY = 1 << 7,      /* In progress/loading */
    IUI_A11Y_STATE_INVALID = 1 << 8,   /* Validation error */
    IUI_A11Y_STATE_REQUIRED = 1 << 9,  /* Required field */
    IUI_A11Y_STATE_READONLY = 1 << 10, /* Read-only (not editable) */
    IUI_A11Y_STATE_MULTISELECTABLE = 1 << 11, /* Multiple selection allowed */
    IUI_A11Y_STATE_HASPOPUP = 1 << 12,        /* Has popup menu/dialog */
} iui_a11y_state_t;

/* Live region priority levels for announcements
 *
 * Reference: https://www.w3.org/WAI/ARIA/apg/practices/names-and-descriptions/
 */
typedef enum iui_a11y_live {
    IUI_A11Y_LIVE_OFF = 0,   /* No automatic announcements */
    IUI_A11Y_LIVE_POLITE,    /* Announce when screen reader is idle */
    IUI_A11Y_LIVE_ASSERTIVE, /* Interrupt and announce immediately */
} iui_a11y_live_t;

/* Heading level for semantic structure (h1-h6) */
typedef enum iui_a11y_heading_level {
    IUI_A11Y_HEADING_NONE = 0,
    IUI_A11Y_HEADING_1 = 1, /* Main title */
    IUI_A11Y_HEADING_2 = 2, /* Major section */
    IUI_A11Y_HEADING_3 = 3, /* Subsection */
    IUI_A11Y_HEADING_4 = 4,
    IUI_A11Y_HEADING_5 = 5,
    IUI_A11Y_HEADING_6 = 6,
} iui_a11y_heading_level_t;

/* Accessibility hint structure
 *
 * Provides semantic information for screen readers. Fill one in and pass it to
 * iui_a11y_notify() or iui_a11y_describe().
 */
typedef struct {
    const char *label;       /* Human-readable name (required for a11y) */
    const char *description; /* Additional help text (optional) */
    const char *hint;        /* Usage hint (e.g., "Double-tap to activate") */
    iui_a11y_role_t role;    /* Semantic role */
    uint32_t state;          /* State flags (iui_a11y_state bitfield) */
    float value_now;         /* Current value (for sliders/progress) */
    float value_min, value_max; /* Min/Max value (for sliders/progress) */
    const char *value_text;     /* Text representation of value (optional) */
    int heading_level;          /* Heading level 1-6 (0 = not a heading) */
    int set_size;               /* Total items in set (for list/radio/tabs) */
    int position_in_set;        /* 1-based position in set */
} iui_a11y_hint;

/* Announcement callback type
 *
 * Called when content should be announced to screen reader
 */
typedef void (*iui_a11y_announce_func_t)(const char *text,
                                         iui_a11y_live_t priority,
                                         void *user);

/* Focus change callback type
 *
 * Called when keyboard focus moves to a new widget
 */
typedef void (*iui_a11y_focus_func_t)(const iui_a11y_hint *widget,
                                      iui_rect_t bounds,
                                      void *user);

/* State change callback type
 *
 * Called when widget state changes (checked, expanded, etc.)
 */
typedef void (*iui_a11y_state_func_t)(const iui_a11y_hint *widget,
                                      uint32_t old_state,
                                      uint32_t new_state,
                                      void *user);

/* Value change callback type
 *
 * Called when slider/progress value changes
 */
typedef void (*iui_a11y_value_func_t)(const iui_a11y_hint *widget,
                                      float old_value,
                                      float new_value,
                                      void *user);

/* Accessibility callbacks structure
 *
 * Platform-specific screen reader integration
 */
typedef struct {
    iui_a11y_announce_func_t announce; /* Text announcement callback */
    iui_a11y_focus_func_t on_focus;    /* Focus change callback */
    iui_a11y_state_func_t on_state;    /* State change callback */
    iui_a11y_value_func_t on_value;    /* Value change callback */
    void *user;                        /* User data for all callbacks */
} iui_a11y_callbacks;

/* Set accessibility callbacks for screen reader integration
 *
 * Pass NULL to disable accessibility callbacks
 */
void iui_set_a11y_callbacks(iui_context *ctx, const iui_a11y_callbacks *cbs);

/* Announce text to screen reader
 *
 * Priority: a11y_live_polite (wait for idle) or a11y_live_assertive (interrupt)
 */
void iui_announce(iui_context *ctx, const char *text, iui_a11y_live_t priority);

/* Accessibility notification kinds for iui_a11y_notify() */
typedef enum {
    IUI_A11Y_EVENT_FOCUS, /* keyboard focus moved to widget: bounds */
    IUI_A11Y_EVENT_STATE, /* widget state changed: old_state, new_state */
    IUI_A11Y_EVENT_VALUE, /* slider/progress value changed: old_value,
                           * new_value
                           */
} iui_a11y_event_type_t;

/* One notification; only the members named for its type are read */
typedef struct {
    iui_a11y_event_type_t type;
    const iui_a11y_hint *widget;
    iui_rect_t bounds;             /* FOCUS */
    uint32_t old_state, new_state; /* STATE */
    float old_value, new_value;    /* VALUE */
} iui_a11y_event_t;

/* Notify the accessibility system of an event
 *
 * Triggers the callback for the event's type (on_focus, on_state or on_value)
 * if registered. A NULL widget is rejected before reaching the platform, and a
 * STATE or VALUE event whose old and new values are equal is not reported.
 */
void iui_a11y_notify(iui_context *ctx, const iui_a11y_event_t *event);

/* Build accessible description from hint
 *
 * Combines label, role, state, and value into natural language
 * @buf: output buffer
 * @buf_size: buffer size
 *
 * Returns number of characters written (excluding null terminator)
 */
int iui_a11y_describe(const iui_a11y_hint *hint, char *buf, size_t buf_size);

/* Ink-Bounds Tracking
 *
 * Tracks the union bounding box of all draw calls within a frame, each limited
 * to the clip rect active when it was issued (so never negative). The box is an
 * estimate of where this frame drew, not a safe region to blit: it does not
 * include pixels that an earlier frame drew and this frame no longer covers (a
 * closed dialog, a shorter list), nor anything the port clears outside it.
 * Flushing only this box can leave stale pixels on the display. A display with
 * two pages also needs the previous frame's box. Use it as a hint, and keep the
 * union with earlier regions or flush the full frame when exactness matters.
 */
void iui_ink_bounds_enable(iui_context *ctx, bool enable);

/* Query the ink-bounds rectangle for the current frame.
 * Returns false if nothing visible was drawn this frame.
 */
bool iui_ink_bounds_get(const iui_context *ctx, iui_rect_t *out);

/* Damage Rectangles
 *
 * The list of screen regions the application must flush, kept by the
 * application's own calls: the library does not find damage by itself. Mark
 * what changes outside the widgets' own drawing, and for a widget that moves or
 * goes away mark both its old and its new extent: the library cannot know where
 * it drew before. Rectangles are rounded outward to whole pixels and clipped to
 * iui_config_t.screen_w x screen_h; the first frame is full damage (the table
 * starts with the whole screen). A display with two pages needs the damage of
 * this frame and of the two before it, as for the ink bounds.
 *
 * Available only when the library is built with CONFIG_FEATURE_DAMAGE (off by
 * default). Nothing here fails: past IUI_MAX_DAMAGE_RECTS rectangles, a new one
 * joins the stored rectangle that grows least, so the list always covers
 * everything added. With no screen size in the configuration the calls do
 * nothing.
 */

/* Add @rect (pixels; an empty or non-finite one is ignored) to the list */
void iui_damage_add(iui_context *ctx, iui_rect_t rect);

/* Copy the list to @out (room for @max rectangles) and return how many there
 * are, even when @max is smaller. When all of them were copied the list is then
 * empty; otherwise it is kept, so a call with a larger @out gets the whole
 * list. With @max 0, or @out NULL, it only counts.
 */
size_t iui_damage_get(iui_context *ctx, iui_rect_t *out, size_t max);

#ifdef __cplusplus
}
#endif

#endif /* IUI_H_ */
