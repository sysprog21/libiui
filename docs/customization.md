# Customization

What an application can change, where the change applies, and how. The build
options (capacities, modules, features) are in [config.md](config.md); this page
is about how the UI looks and moves. Every recipe below is compiled and run by
the unit tests (`tests/api-examples/customization.inc`,
`tests/test-api-examples.c`), and `make check-docs` fails when a block here is
stale.

## What can be changed

| What | Scope | Mechanism |
|------|-------|-----------|
| Color roles | one context, at run time | `iui_set_theme()` with an `iui_theme_t` |
| Some colors of a widget | one widget instance | the widget's options (slider colors) |
| Widget styles | one widget instance | `style`, `kind` and similar fields of the options |
| Component dimensions (`IUI_*` macros of `iui-spec.h`) | the whole build | define the macro before including `iui.h`, or `-D` |
| Base size | one context, at init | `font_height` of `iui_config_t` |
| Type scale, shape and spacing tokens | one context, at run time | `iui_set_style()` with an `iui_style` descriptor |
| Motion durations | the whole build | the `IUI_DURATION_*` macros (few are used inside the library) |

## Color roles

`iui_theme_t` holds 32 ARGB colors (`0xAARRGGBB`), the Material 3 roles.
`iui_theme_light()` and `iui_theme_dark()` return the built-in themes, and
`iui_get_theme()` the one a context uses. `iui_set_theme()` copies the struct
into the context, so it can be a local; it takes effect for the next draw call
and changes only that context.

| Group | Roles |
|-------|-------|
| Primary | `primary`, `on_primary`, `primary_container`, `on_primary_container` |
| Secondary | `secondary`, `on_secondary`, `secondary_container`, `on_secondary_container` |
| Tertiary | `tertiary`, `on_tertiary`, `tertiary_container`, `on_tertiary_container` |
| Surface | `surface`, `on_surface`, `surface_variant`, `on_surface_variant`, `surface_container_lowest`, `surface_container_low`, `surface_container`, `surface_container_high`, `surface_container_highest` |
| Outline | `outline`, `outline_variant` |
| Error | `error`, `on_error`, `error_container`, `on_error_container` |
| Utility | `shadow`, `scrim`, `inverse_surface`, `inverse_on_surface`, `inverse_primary` |
| Focus | `focus_ring` |

`iui_theme_validate_contrast()` (with `CONFIG_FEATURE_ACCESSIBILITY`) checks 14
foreground and background pairs against WCAG AA for normal text (4.5:1) and
returns the number of failing pairs; 0 means all pass. The pairs are each
`on_*` role against its fill (primary, secondary, tertiary and error, their
containers, `surface`, `surface_variant` and `inverse_surface`) and `on_surface`
against `surface_container`, `surface_container_high` and
`surface_container_highest`; `surface_container_low` and
`surface_container_lowest` are not checked. `iui_contrast_ratio()` and
`iui_relative_luminance()` give the numbers behind it. The built-in themes are
the defaults; `iui_set_theme()` accepts a theme that fails the check.

### Recipe: a custom theme

<!-- example: recipe-theme -->
```c
/* Start from a built-in theme, change the roles, check the contrast and
 * install the result. iui_set_theme() copies it.
 */
iui_theme_t brand = *iui_theme_dark();
brand.primary = 0xff7fd6a2;
brand.on_primary = 0xff003822;
brand.primary_container = 0xff005234;
brand.on_primary_container = 0xff9af3bd;
int failures = iui_theme_validate_contrast(&brand);
if (failures == 0)
    iui_set_theme(ctx, &brand);
```

## Typography

`iui_text_styled()` draws text in one role of the type scale. The sizes come
from the context's `iui_typography_scale`, which `iui_set_style()` can replace
(see [Style descriptor](#style-descriptor)); the layout moves down by 1.2 times
the role's size. Without `CONFIG_FEATURE_TYPOGRAPHY` the call draws at the
context font size and leaves the layout in place.

| Role | Field | Size (px) |
|------|-------|-----------|
| `IUI_TEXT_HEADLINE_SMALL` | `headline_small` | 24 |
| `IUI_TEXT_TITLE_LARGE` | `title_large` | 22 |
| `IUI_TEXT_TITLE_MEDIUM` | `title_medium` | 16 |
| `IUI_TEXT_TITLE_SMALL` | `title_small` | 14 |
| `IUI_TEXT_BODY_LARGE` | `body_large` | 16 |
| `IUI_TEXT_BODY_MEDIUM` | `body_medium` | 14 |
| `IUI_TEXT_BODY_SMALL` | `body_small` | 12 |
| `IUI_TEXT_LABEL_LARGE` | `label_large` | 14 |
| `IUI_TEXT_LABEL_MEDIUM` | `label_medium` | 12 |
| `IUI_TEXT_LABEL_SMALL` | `label_small` | 11 |

The struct also has `display_large`, `display_medium`, `display_small`,
`headline_large` and `headline_medium`; they are 0 and have no role.

### Recipe: text in the type roles

<!-- example: recipe-type -->
```c
/* Text in the roles of the type scale: each role has a fixed size, and the
 * layout moves down by 1.2 times that size.
 */
iui_text_styled(ctx, IUI_TEXT_HEADLINE_SMALL, IUI_ALIGN_LEFT, "Settings");
iui_text_styled(ctx, IUI_TEXT_BODY_MEDIUM, IUI_ALIGN_LEFT, "%d items", 3);
iui_text_styled(ctx, IUI_TEXT_LABEL_SMALL, IUI_ALIGN_LEFT, "Updated today");
```

### Recipe: a denser or larger base size

<!-- example: recipe-size -->
```c
/* The font height of the config sets the base size: the row height
 * (1.5 times it) and the corner radius follow it. Pick it once, at init.
 */
iui_config_t config = {
    .buffer = storage,
    .buffer_size = iui_min_memory_size(),
    .font_height = font_height, /* 14 for a dense UI, 20 for a large one */
    .renderer = {.draw_box = host_draw_box,
                 .draw_text = host_draw_text,
                 .set_clip_rect = host_set_clip,
                 .text_width = host_text_width},
};
iui_context *ctx = iui_init(&config);
```

This changes the base size only. It does not rescale the type roles, and the
component dimensions in dp stay as specified.

## Shape, spacing and elevation

The context holds `iui_shape_tokens` (`none`, `extra_small`, `small`, `medium`,
`large`, `extra_large`, `full`: 0, 2, 4, 8, 12 and 16 px; `full` is 0, meant to
be computed from the element's height) and `iui_spacing_tokens` (`none`, `xxs`,
`xs`, `sm`, `md`, `lg`, `xl`, `xxl`: 0, 4, 8, 12, 16, 24, 32 and 48 px).
`iui_set_style()` replaces either (see [Style descriptor](#style-descriptor)).
Widgets read the spacing tokens in a few places (the snackbar padding, and the
text insets of a dropdown: label, value and helper text); corner radii come from the
dimension macros below, moved by the shape tokens where a widget reads them (`IUI_SHAPE_FULL` and `IUI_SHAPE_EXTRA_LARGE` among
them). `iui_spacing_snap()` rounds a value to the 4 dp grid. Elevation has the
levels `IUI_ELEVATION_0` (flat), `IUI_ELEVATION_1`, `IUI_ELEVATION_2`,
`IUI_ELEVATION_3`, `IUI_ELEVATION_4` and `IUI_ELEVATION_5` in the
`iui_elevation_t` enum, which components pass to `iui_draw_shadow()`; with `CONFIG_FEATURE_SHADOWS` off,
shadows draw nothing.

The dimension of each component (`IUI_SLIDER_TRACK_HEIGHT`,
`IUI_FAB_SMALL_SIZE` and the rest) is a macro of `include/iui-spec.h`, listed
with its default in [config.md](config.md). A build sets one with
`-DIUI_SLIDER_TRACK_HEIGHT=6.f` or a `#define` before `iui.h`. It applies to
every context of that build.

## Style descriptor

`iui_style` gathers the type scale, the shape tokens and the spacing tokens of
one context in a versioned struct: `version` is `IUI_STYLE_VERSION` and `size`
is `sizeof(iui_style)`, so a later library can accept this layout by its size.
`iui_set_style()` copies the tables it is given into the context; a NULL table
keeps the context's own, and nothing else is touched: another context, the
built-in defaults and the widget options keep their values.

- A context starts with the defaults in the tables above. Passing the defaults
  back draws exactly what a context draws without the call (the unit tests
  compare the drawn frames, and the goldens do not change).
- The call returns false and changes nothing if the context or descriptor is
  NULL, the version is not `IUI_STYLE_VERSION`, `size` is smaller than
  `sizeof(iui_style)`, or any value is negative, above 4096 or not finite. The ten sizes
  that have a text role must also be above zero.
- The change applies from the next draw call. It is a copy of a few dozen
  floats, so call it when the style changes, not every frame.
- A type role sets the font height the library lays out and clips with; it is
  the renderer's `draw_text` that decides the glyph size it draws.
- Without `CONFIG_FEATURE_TYPOGRAPHY` the type scale is stored but no text uses it.
- Shape tokens: a button's pill takes `full` when it is above 0 and below half
  the button height; a card moves its radius by the change of `large` from the
  default, a chip by `medium` and a text field by `small`.

### Recipe: a dense style for one context

<!-- example: recipe-style -->
```c
/* A denser type scale and tighter gaps for this context. Tables that the
 * descriptor leaves NULL keep their values, and other contexts are not
 * touched. Call it once, not per frame.
 */
iui_typography_scale dense = {
    .headline_small = 20.f, .title_large = 18.f,  .title_medium = 14.f,
    .title_small = 12.f,    .body_large = 14.f,   .body_medium = 12.f,
    .body_small = 11.f,     .label_large = 12.f,  .label_medium = 11.f,
    .label_small = 10.f,
};
iui_spacing_tokens tight = {0.f, 2.f, 4.f, 6.f, 8.f, 12.f, 16.f, 24.f};
bool ok = iui_set_style(ctx, &(iui_style) {.version = IUI_STYLE_VERSION,
                                           .size = sizeof(iui_style),
                                           .typography = &dense,
                                           .spacing = &tight});
```

## Motion

The durations are macros of `include/iui-spec.h`, in seconds, each overridable
at build time. Inside the library only `IUI_DURATION_SHORT_4` is used (the
slider thumb and the layout animation, and the default of
`iui_motion_progress()`); the others are the Material 3 values for an
application's own animations.

| Macro | Seconds | Material 3 use |
|-------|---------|----------------|
| `IUI_DURATION_SHORT_1` | 0.05 | ripple start |
| `IUI_DURATION_SHORT_2` | 0.10 | toggle states |
| `IUI_DURATION_SHORT_3` | 0.15 | hover effects |
| `IUI_DURATION_SHORT_4` | 0.20 | button press |
| `IUI_DURATION_MEDIUM_1` | 0.25 | component enter and exit |
| `IUI_DURATION_MEDIUM_2` | 0.30 | menu open |
| `IUI_DURATION_MEDIUM_3` | 0.35 | dialog reveal |
| `IUI_DURATION_MEDIUM_4` | 0.40 | complex reveals |
| `IUI_DURATION_LONG_1` | 0.45 | complex animations |
| `IUI_DURATION_LONG_2` | 0.50 | full-screen |

An application's own animation uses `iui_ease()` with one of
`IUI_EASING_LINEAR`, `IUI_EASING_STANDARD`, `IUI_EASING_STANDARD_DECELERATE`,
`IUI_EASING_STANDARD_ACCELERATE`, `IUI_EASING_EMPHASIZED`,
`IUI_EASING_EMPHASIZED_DECELERATE` or `IUI_EASING_EMPHASIZED_ACCELERATE`, and
`iui_motion_progress()` with an `iui_motion_config`. Both need
`CONFIG_FEATURE_ANIMATION`.

## Per-instance overrides

An options struct restyles one widget and leaves the next one alone:

- `iui_button_options.style` (text buttons): `IUI_BUTTON_TONAL`,
  `IUI_BUTTON_FILLED`, `IUI_BUTTON_OUTLINED`, `IUI_BUTTON_TEXT`,
  `IUI_BUTTON_ELEVATED`; `kind` picks the form (text, icon, FAB, extended FAB),
  `icon_style` styles an icon button and `fab_size` sizes a FAB.
- `iui_slider_options`: `active_track_color`, `inactive_track_color` and
  `handle_color` (0 keeps the theme's).
- `iui_textfield_options.style`, `iui_card_begin()`'s `style`, `iui_tabs()`'s
  `style` and the chip type choose among the variants.

Colors other than the slider's come only from the theme; the `iui_draw_*`
functions take explicit colors for drawing of your own.

### Recipe: a restyled component

<!-- example: recipe-restyle -->
```c
/* Options restyle one instance; the next widget keeps the theme's look. */
iui_slider_options warm = {
    .active_track_color = 0xffd9822b,
    .handle_color = 0xffd9822b,
};
iui_slider(ctx, first, 0.f, 100.f, 1.f, &warm);
iui_slider(ctx, second, 0.f, 100.f, 1.f, NULL);
iui_button(ctx, &(iui_button_options) {.label = "Save",
                                       .style = IUI_BUTTON_FILLED});
```

## What is not there

- The style descriptor covers the type scale, the shape tokens and the spacing
  tokens; colors stay in the theme, and there is no getter for the tokens
  (keep the tables you passed).
- The overrides are separate mechanisms (the theme, the style descriptor, widget
  options, build macros), not one struct.
- Only the slider options carry per-instance colors; the style descriptor is per
  context, not per widget.
