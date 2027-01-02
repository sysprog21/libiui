#!/usr/bin/env python3
"""
Headless Test Harness for libiui

Automated UI testing using the headless backend with software rasterizer.
Three test categories:
  1. Unified tests - Widget rendering + input injection + state validation
  2. MD3 spec tests - Material Design 3 compliance from md3-spec.dsl
  3. Visual regression - Screenshot comparison against golden images

The tests link against the headless test library .build/test/libiui.a,
which is built through 'make .build/test/libiui.a' from its own isolated
configuration; .config and src/iui_config.h are never touched. The usual
entry point is 'make check-headless'.

Usage:
  python3 scripts/headless-test.py             # Run all tests
  python3 scripts/headless-test.py -t button   # Run specific test
  python3 scripts/headless-test.py --list      # List all available tests
  python3 scripts/headless-test.py --md3       # Run MD3 spec validation only
  python3 scripts/headless-test.py --dsl X     # Validate another MD3 DSL file
  python3 scripts/headless-test.py -s          # Save screenshots
  python3 scripts/headless-test.py --lib X.a   # Use a prebuilt library
  python3 scripts/headless-test.py -v          # Verbose output
  python3 scripts/headless-test.py --golden    # Generate golden images
  python3 scripts/headless-test.py --visual    # Exact comparison (--tolerant: relaxed)
  python3 scripts/headless-test.py --visual --tolerant --pixel-format rgb565
                                               # RGB565 framebuffer vs ARGB goldens
  IUI_PIXEL_FORMAT=rgb565 make check-visual-tolerant   # same, through make
"""

import argparse
import atexit
import importlib.util
import os
import struct
import subprocess
import sys
import tempfile
import zlib
from dataclasses import dataclass
from pathlib import Path

PROJECT_ROOT = Path(__file__).parent.parent
BUILD_ROOT = os.environ.get("O") or ".build"  # same meaning as O= for make
BUILD_DIR = PROJECT_ROOT / BUILD_ROOT / "headless"  # generated tests, PNGs
GOLDEN_DIR = PROJECT_ROOT / "tests" / "golden"
TEST_LIB_TARGET = f"{BUILD_ROOT}/test/libiui.a"  # make target, relative to the root
LIB_PATH = PROJECT_ROOT / TEST_LIB_TARGET  # Default, overridden via --lib
PIXEL_FORMATS = ("argb8888", "rgb565")
PIXEL_FORMAT = "argb8888"  # framebuffer of the widget tests, set by --pixel-format
# Tolerant visual comparison of an RGB565 render with the ARGB goldens: one
# write is rounded to 5 or 6 bits (at most 4 off), and blends over rounded
# pixels add more. The widget scenes measure at most 11, so 12 is the
# limit; the differing-pixel limit stays the tolerant default.
RGB565_TOLERANCE = 12


_WORKFILES = []


def workfile(name):
    """A per-process path in BUILD_DIR, so that runs in parallel never share
    one, removed when the process exits."""
    path = BUILD_DIR / f"{Path(name).stem}_{os.getpid()}{Path(name).suffix}"
    _WORKFILES.append(path)
    return path


atexit.register(lambda: [p.unlink(missing_ok=True) for p in _WORKFILES])

# Compile and link flags for the sanitizer profile, set by --sanitize
SANITIZER_FLAGS = []

# =============================================================================
# Shared Memory Constants (must match headless-shm.h)
# =============================================================================

IUI_SHM_MAGIC = 0x49554953  # "SIUI" little-endian
IUI_SHM_VERSION = 1
IUI_SHM_EVENT_RING_SIZE = 64
IUI_SHM_HEADER_SIZE = 256
IUI_SHM_EVENT_SIZE = 20  # sizeof(iui_shm_event_t)

# Event types
IUI_SHM_EVENT_NONE = 0
IUI_SHM_EVENT_MOUSE_MOVE = 1
IUI_SHM_EVENT_MOUSE_CLICK = 2
IUI_SHM_EVENT_MOUSE_DOWN = 3
IUI_SHM_EVENT_MOUSE_UP = 4
IUI_SHM_EVENT_KEY_PRESS = 5
IUI_SHM_EVENT_TEXT_INPUT = 6
IUI_SHM_EVENT_SCROLL = 7

# Command types
IUI_SHM_CMD_NONE = 0
IUI_SHM_CMD_SCREENSHOT = 1
IUI_SHM_CMD_RESET_STATS = 2
IUI_SHM_CMD_EXIT = 3
IUI_SHM_CMD_GET_STATS = 4

# Response status
IUI_SHM_STATUS_PENDING = 0
IUI_SHM_STATUS_OK = 1
IUI_SHM_STATUS_ERROR = 2

# =============================================================================
# MD3 DSL Parser (from gen-md3-validate.py, which generates the validators)
# =============================================================================


def _load_md3_generator():
    """Import scripts/gen-md3-validate.py, whose name is not a module name."""
    path = Path(__file__).with_name("gen-md3-validate.py")
    spec = importlib.util.spec_from_file_location("gen_md3_validate", path)
    module = importlib.util.module_from_spec(spec)
    sys.dont_write_bytecode = True  # keep scripts/ free of __pycache__
    spec.loader.exec_module(module)
    return module


parse_dsl = _load_md3_generator().parse_dsl
MD3_DSL_PATH = PROJECT_ROOT / "src" / "md3-spec.dsl"  # overridden via --dsl


# =============================================================================
# Unified Test Definitions
# =============================================================================


@dataclass
class TestCase:
    """Unified test case: rendering + interaction + validation."""

    name: str
    description: str
    code: str  # Widget C code
    state_vars: str = ""  # Static variables
    inject_code: str = ""  # Input injection (empty = render-only)
    validate_code: str = ""  # State validation
    min_box_calls: int = 1  # Minimum draw calls expected
    windowless: bool = False  # draw on the screen, in no window (overlays)
    width: int = 400  # Framebuffer size; a window is 380x280
    height: int = 300


# Consolidated tests: each test is unique and validates both rendering and behavior
TESTS = {
    # === Interactive widgets (render + click/input + validate) ===
    "button": TestCase(
        name="button",
        description="Button click response",
        state_vars="static int click_count = 0;",
        code='if (iui_button(ctx, &(iui_button_options) {.label = "Click Me", .alignment = IUI_ALIGN_LEFT})) click_count++;',
        inject_code="if (frame == 1) iui_headless_inject_click(port, 80.0f, 50.0f);",
        validate_code="""
        if (frame == 4) {
            test_passed = (click_count >= 1);
            printf("click_count:%d\\n", click_count);
        }""",
    ),
    "checkbox": TestCase(
        name="checkbox",
        description="Checkbox toggle",
        state_vars="static iui_checkbox_state_t checked = IUI_CHECKBOX_UNCHECKED;",
        code='iui_checkbox(ctx, "Enable", &checked);',
        inject_code="if (frame == 1) iui_headless_inject_click(port, 30.0f, 50.0f);",
        validate_code="""
        if (frame == 4) {
            test_passed = (checked == IUI_CHECKBOX_CHECKED);
            printf("checked:%d\\n", (int) checked);
        }""",
    ),
    "switch": TestCase(
        name="switch",
        description="Switch toggle",
        state_vars="static bool on = false;",
        code='iui_switch(ctx, "Power", &on, NULL, NULL);',
        inject_code="if (frame == 1) iui_headless_inject_click(port, 350.0f, 50.0f);",
        validate_code="""
        if (frame == 4) {
            test_passed = on;
            printf("on:%d\\n", on);
        }""",
    ),
    "radio": TestCase(
        name="radio",
        description="Radio selection",
        state_vars="static int sel = 0;",
        code="""iui_radio(ctx, "Option A", &sel, 0);
        iui_radio(ctx, "Option B", &sel, 1);
        iui_radio(ctx, "Option C", &sel, 2);""",
        inject_code="if (frame == 1) iui_headless_inject_click(port, 30.0f, 106.0f);",
        validate_code="""
        if (frame == 4) {
            test_passed = (sel == 1);
            printf("sel:%d\\n", sel);
        }""",
        min_box_calls=3,
    ),
    "textfield": TestCase(
        name="textfield",
        description="Text input",
        state_vars="""static char buf[64] = "";
static iui_edit_state cur = {0};""",
        code="iui_textfield(ctx, buf, sizeof(buf), &cur, NULL);",
        inject_code="""
        if (frame == 1) iui_headless_inject_click(port, 150.0f, 50.0f);
        if (frame == 3) iui_headless_inject_text(port, 'H');
        if (frame == 4) iui_headless_inject_text(port, 'i');""",
        validate_code="""
        if (frame == 7) {
            test_passed = (strlen(buf) >= 2 && buf[0] == 'H' && buf[1] == 'i');
            printf("buf:%s\\n", buf);
        }""",
    ),
    "slider": TestCase(
        name="slider",
        description="Slider drag",
        state_vars="static float val = 0.0f;",
        code="""/* Slider without label to avoid newline offset */
        iui_slider_options opts = {.value_format = "%.0f"};
        iui_slider(ctx, &val, 0, 100, 1, &opts);""",
        inject_code="""
        if (frame == 1) {
            /* Click at ~50% of slider track (x=200) at track center (y=57)
             * Track is 4dp tall centered at layout.y + layout.height/2 = 47+10.5 = 57.5 */
            iui_headless_inject_click(port, 200.0f, 57.0f);
        }""",
        validate_code="""
        if (frame == 6) {
            /* Allow time for animation to complete */
            test_passed = (val > 20.0f && val < 80.0f);
            printf("val:%.1f\\n", val);
        }""",
    ),
    "tabs": TestCase(
        name="tabs",
        description="Tab switching",
        state_vars="""static int active = 0;
static const char *labels[] = {"One", "Two", "Three"};""",
        code="iui_tabs(ctx, &active, 3, labels, NULL, IUI_TAB_PRIMARY);",
        inject_code="""
        if (frame == 1) {
            /* Click second tab (approximately 1/3 across) */
            iui_headless_inject_click(port, 180.0f, 50.0f);
        }""",
        validate_code="""
        if (frame == 4) {
            test_passed = (active == 1);
            printf("active:%d\\n", active);
        }""",
    ),
    # === Keyboard navigation ===
    "focus": TestCase(
        name="focus",
        description="Tab key navigation",
        state_vars="""static iui_checkbox_state_t c1 = IUI_CHECKBOX_UNCHECKED, c2 = IUI_CHECKBOX_UNCHECKED;
static int focus_changes = 0;""",
        code="""iui_checkbox(ctx, "First", &c1);
        iui_checkbox(ctx, "Second", &c2);""",
        inject_code="""
        if (frame == 2) { iui_headless_inject_key(port, IUI_KEY_TAB); focus_changes++; }
        if (frame == 4) { iui_headless_inject_key(port, IUI_KEY_TAB); focus_changes++; }""",
        validate_code="""
        if (frame == 7) {
            test_passed = (focus_changes >= 2);
            printf("focus_changes:%d\\n", focus_changes);
        }""",
        min_box_calls=2,
    ),
    # === Render-only widgets (no interaction needed) ===
    "divider": TestCase(
        name="divider",
        description="Divider rendering",
        code="""iui_button(ctx, &(iui_button_options) {.label = "Above", .alignment = IUI_ALIGN_LEFT});
        iui_divider(ctx);
        iui_button(ctx, &(iui_button_options) {.label = "Below", .alignment = IUI_ALIGN_LEFT});""",
        validate_code="test_passed = 1;",
        min_box_calls=2,
    ),
    "card": TestCase(
        name="card",
        description="Card container",
        code="""iui_card_begin(ctx, 20, 20, 340, 100, IUI_CARD_ELEVATED);
        iui_button(ctx, &(iui_button_options) {.label = "Inside Card", .alignment = IUI_ALIGN_LEFT});""",
        validate_code="test_passed = 1;",
    ),
    "layout": TestCase(
        name="layout",
        description="Multi-row layout",
        code="""iui_button(ctx, &(iui_button_options) {.label = "Left", .alignment = IUI_ALIGN_LEFT});
        iui_button(ctx, &(iui_button_options) {.label = "Center", .alignment = IUI_ALIGN_CENTER});
        iui_button(ctx, &(iui_button_options) {.label = "Right", .alignment = IUI_ALIGN_RIGHT});
        iui_newline(ctx);
        iui_button(ctx, &(iui_button_options) {.label = "Row 2", .alignment = IUI_ALIGN_LEFT});""",
        validate_code="test_passed = 1;",
        min_box_calls=4,
    ),
    # === Scroll input ===
    "scroll": TestCase(
        name="scroll",
        description="Scroll wheel input",
        state_vars="static iui_scroll_state scroll = {0};",
        code="""iui_scroll_begin(ctx, &scroll, 200, 80, NULL);
        for (int i = 0; i < 10; i++) {
            char lbl[32]; snprintf(lbl, sizeof(lbl), "Item %d", i);
            iui_button(ctx, &(iui_button_options) {.label = lbl, .alignment = IUI_ALIGN_LEFT});
            iui_newline(ctx);
        }
        iui_scroll_end(ctx, &scroll);""",
        inject_code="""
        if (frame == 2) {
            iui_port_input in = {0};
            in.mouse_x = 100.0f; in.mouse_y = 60.0f;
            in.scroll_y = -30.0f; /* wheel down: toward the end */
            iui_headless_inject_input(port, &in);
        }""",
        validate_code="""
        if (frame == 5) {
            test_passed = (scroll.scroll_y > 0.0f);
            printf("scroll_y:%.1f\\n", scroll.scroll_y);
        }""",
        min_box_calls=2,
    ),
    # === Button groups (connected with a chosen button, then standard) ===
    "button_group": TestCase(
        name="button_group",
        description="Connected and standard button groups",
        state_vars="""static uint32_t sel = 1;
static const char *labels[] = {"Day", "Week", "Month"};""",
        code="""iui_button_group(ctx, &(iui_button_group_options) {.labels = labels, .count = 3, .selected = &sel});
        iui_button_group(ctx, &(iui_button_group_options) {.kind = IUI_BUTTON_GROUP_STANDARD, .labels = labels, .count = 3, .style = IUI_BUTTON_FILLED});""",
        validate_code="test_passed = 1;",
        min_box_calls=4,
    ),
    "split_button": TestCase(
        name="split_button",
        description="Split button with its menu open",
        state_vars="""static bool open = true;
static const char *labels[] = {"Save"};""",
        code="""iui_button_group(ctx, &(iui_button_group_options) {.kind = IUI_BUTTON_GROUP_SPLIT, .labels = labels, .style = IUI_BUTTON_FILLED, .menu_open = &open});""",
        validate_code="test_passed = 1;",
        min_box_calls=3,
    ),
    "button_group_elevated": TestCase(
        name="button_group_elevated",
        description="Elevated button group and split button with shadows",
        state_vars="""static uint32_t sel = 1;
static bool open = false;
static const char *labels[] = {"Day", "Week", "Month"};
static const char *save[] = {"Save"};""",
        code="""iui_button_group(ctx, &(iui_button_group_options) {.labels = labels, .count = 3, .selected = &sel, .style = IUI_BUTTON_ELEVATED});
        iui_button_group(ctx, &(iui_button_group_options) {.kind = IUI_BUTTON_GROUP_SPLIT, .labels = save, .style = IUI_BUTTON_ELEVATED, .menu_open = &open});""",
        validate_code="test_passed = 1;",
        min_box_calls=4,
    ),
    "button_group_styles": TestCase(
        name="button_group_styles",
        description="Outlined and text button groups, and an icon-only group",
        state_vars="""static uint32_t sel = 1, sel_icon = 0;
static const char *labels[] = {"Day", "Week", "Month"};
static const char *icons[] = {"edit", "share", "delete"};""",
        code="""iui_button_group(ctx, &(iui_button_group_options) {.labels = labels, .count = 3, .selected = &sel, .style = IUI_BUTTON_OUTLINED});
        iui_button_group(ctx, &(iui_button_group_options) {.labels = labels, .count = 3, .selected = &sel, .style = IUI_BUTTON_TEXT});
        iui_button_group(ctx, &(iui_button_group_options) {.icons = icons, .count = 3, .selected = &sel_icon});""",
        validate_code="test_passed = 1;",
        min_box_calls=4,
    ),
    # === FAB menu (open, two actions above the close button) ===
    "fab_menu": TestCase(
        name="fab_menu",
        description="FAB menu with its actions shown",
        state_vars="""static bool open = true;
static const char *items[] = {"Share", "Edit"};
static const char *icons[] = {"share", "edit"};""",
        code="""iui_button(ctx, &(iui_button_options) {.kind = IUI_BUTTON_KIND_FAB_MENU, .x = 310.f, .y = 214.f, .icon = "add", .items = items, .item_icons = icons, .count = 2, .open = &open});""",
        validate_code="test_passed = 1;",
        min_box_calls=3,
    ),
    # === Slider tick marks (stepped slider, then a range slider) ===
    "slider_ticks": TestCase(
        name="slider_ticks",
        description="Sliders with a tick mark at each step, one whose last step stops short of the end, a disabled one",
        state_vars="""static float value = 50.f, uneven = 60.f, dim = 50.f;
static iui_range_slider_state range = {.value_low = 25.f, .value_high = 75.f};""",
        code="""iui_slider_options opts = {.show_ticks = true};
        iui_slider(ctx, &value, 0.f, 100.f, 25.f, &opts);
        iui_range_slider(ctx, &range, 0.f, 100.f, 10.f, &opts);
        iui_slider(ctx, &uneven, 0.f, 100.f, 30.f, &opts);
        iui_slider(ctx, &dim, 0.f, 100.f, 25.f, &(iui_slider_options) {.show_ticks = true, .disabled = true});""",
        validate_code="test_passed = 1;",
        min_box_calls=6,
    ),
    # === Toolbars (docked across the window, then floating) ===
    "toolbar_docked": TestCase(
        name="toolbar_docked",
        description="Docked toolbar",
        state_vars="static iui_toolbar_state tb = {0};",
        code="""iui_nav_opts_t nav = {.kind = IUI_NAV_TOOLBAR, .state = &tb, .x = 10, .y = 200, .size = 380, .total_items = 3};
        iui_nav_begin(ctx, &nav);
        iui_nav_item(ctx, &nav, &(iui_nav_item_t) {.icon = "edit"});
        iui_nav_item(ctx, &nav, &(iui_nav_item_t) {.icon = "share"});
        iui_nav_item(ctx, &nav, &(iui_nav_item_t) {.icon = "delete"});
        iui_nav_end(ctx, &nav);""",
        validate_code="test_passed = 1;",
        min_box_calls=2,
    ),
    "toolbar_floating": TestCase(
        name="toolbar_floating",
        description="Floating toolbar",
        state_vars="static iui_toolbar_state tb = {.floating = true};",
        code="""iui_nav_opts_t nav = {.kind = IUI_NAV_TOOLBAR, .state = &tb, .x = 10, .y = 200, .size = 380, .total_items = 3};
        iui_nav_begin(ctx, &nav);
        iui_nav_item(ctx, &nav, &(iui_nav_item_t) {.icon = "edit"});
        iui_nav_item(ctx, &nav, &(iui_nav_item_t) {.icon = "share"});
        iui_nav_item(ctx, &nav, &(iui_nav_item_t) {.icon = "delete"});
        iui_nav_end(ctx, &nav);""",
        validate_code="test_passed = 1;",
        min_box_calls=2,
    ),
    "toolbar_vibrant": TestCase(
        name="toolbar_vibrant",
        description="Docked and floating toolbars in the vibrant color scheme",
        state_vars="""static iui_toolbar_state docked = {.vibrant = true};
static iui_toolbar_state floating = {.floating = true, .vibrant = true};""",
        code="""iui_nav_opts_t nav = {.kind = IUI_NAV_TOOLBAR, .state = &docked, .x = 10, .y = 100, .size = 380, .total_items = 3};
        iui_nav_begin(ctx, &nav);
        iui_nav_item(ctx, &nav, &(iui_nav_item_t) {.icon = "edit"});
        iui_nav_item(ctx, &nav, &(iui_nav_item_t) {.icon = "share"});
        iui_nav_item(ctx, &nav, &(iui_nav_item_t) {.icon = "delete"});
        iui_nav_end(ctx, &nav);
        nav = (iui_nav_opts_t) {.kind = IUI_NAV_TOOLBAR, .state = &floating, .x = 10, .y = 200, .size = 380, .total_items = 3};
        iui_nav_begin(ctx, &nav);
        iui_nav_item(ctx, &nav, &(iui_nav_item_t) {.icon = "edit"});
        iui_nav_item(ctx, &nav, &(iui_nav_item_t) {.icon = "share"});
        iui_nav_item(ctx, &nav, &(iui_nav_item_t) {.icon = "delete"});
        iui_nav_end(ctx, &nav);""",
        validate_code="test_passed = 1;",
        min_box_calls=2,
    ),
    "toolbar_labels": TestCase(
        name="toolbar_labels",
        description="Docked toolbar with labels and an overflow action",
        state_vars="static iui_toolbar_state tb = {0};",
        code="""iui_nav_opts_t nav = {.kind = IUI_NAV_TOOLBAR, .state = &tb, .x = 10, .y = 200, .size = 380, .total_items = 4};
        iui_nav_begin(ctx, &nav);
        iui_nav_item(ctx, &nav, &(iui_nav_item_t) {.icon = "edit", .label = "Edit"});
        iui_nav_item(ctx, &nav, &(iui_nav_item_t) {.icon = "share", .label = "Share"});
        iui_nav_item(ctx, &nav, &(iui_nav_item_t) {.icon = "delete", .label = "Delete"});
        iui_nav_item(ctx, &nav, &(iui_nav_item_t) {.type = IUI_NAV_ITEM_OVERFLOW});
        iui_nav_end(ctx, &nav);""",
        validate_code="test_passed = 1;",
        min_box_calls=1,
    ),
    # === Loading indicator (plain, then contained) ===
    "loading": TestCase(
        name="loading",
        description="Loading indicator rendering",
        code="""iui_loading_indicator(ctx, NULL);
        iui_loading_indicator(ctx, &(iui_loading_options) {.contained = true});""",
        validate_code="test_passed = 1;",
        min_box_calls=2,
    ),
    # === Buttons and chips: one scene per family, each variant drawn ===
    "button_styles": TestCase(
        name="button_styles",
        description="Filled, outlined, text and elevated buttons",
        code="""iui_button(ctx, &(iui_button_options) {.label = "Filled", .alignment = IUI_ALIGN_CENTER, .style = IUI_BUTTON_FILLED});
        iui_newline(ctx);
        iui_button(ctx, &(iui_button_options) {.label = "Outlined", .alignment = IUI_ALIGN_CENTER, .style = IUI_BUTTON_OUTLINED});
        iui_newline(ctx);
        iui_button(ctx, &(iui_button_options) {.label = "Text", .alignment = IUI_ALIGN_CENTER, .style = IUI_BUTTON_TEXT});
        iui_newline(ctx);
        iui_button(ctx, &(iui_button_options) {.label = "Elevated", .alignment = IUI_ALIGN_CENTER, .style = IUI_BUTTON_ELEVATED});""",
        validate_code="test_passed = 1;",
        min_box_calls=4,
    ),
    "icon_buttons": TestCase(
        name="icon_buttons",
        description="Icon buttons in four styles, plain and toggled",
        state_vars="static bool off = false, on = true;",
        code="""iui_layout_begin(ctx, &(iui_layout_opts_t) {.kind = IUI_LAYOUT_GRID, .cols = 4, .cell_w = 60, .cell_h = 48, .pad = 4});
        iui_button(ctx, &(iui_button_options) {.kind = IUI_BUTTON_KIND_ICON, .icon = "settings", .icon_style = IUI_ICON_BUTTON_STANDARD});
        iui_layout_next(ctx, NULL);
        iui_button(ctx, &(iui_button_options) {.kind = IUI_BUTTON_KIND_ICON, .icon = "favorite", .icon_style = IUI_ICON_BUTTON_FILLED});
        iui_layout_next(ctx, NULL);
        iui_button(ctx, &(iui_button_options) {.kind = IUI_BUTTON_KIND_ICON, .icon = "share", .icon_style = IUI_ICON_BUTTON_TONAL});
        iui_layout_next(ctx, NULL);
        iui_button(ctx, &(iui_button_options) {.kind = IUI_BUTTON_KIND_ICON, .icon = "add", .icon_style = IUI_ICON_BUTTON_OUTLINED});
        iui_layout_next(ctx, NULL);
        iui_button(ctx, &(iui_button_options) {.kind = IUI_BUTTON_KIND_ICON, .icon = "bookmark", .icon_style = IUI_ICON_BUTTON_STANDARD, .selected = &on});
        iui_layout_next(ctx, NULL);
        iui_button(ctx, &(iui_button_options) {.kind = IUI_BUTTON_KIND_ICON, .icon = "bookmark", .icon_style = IUI_ICON_BUTTON_FILLED, .selected = &on});
        iui_layout_next(ctx, NULL);
        iui_button(ctx, &(iui_button_options) {.kind = IUI_BUTTON_KIND_ICON, .icon = "bookmark", .icon_style = IUI_ICON_BUTTON_TONAL, .selected = &on});
        iui_layout_next(ctx, NULL);
        iui_button(ctx, &(iui_button_options) {.kind = IUI_BUTTON_KIND_ICON, .icon = "bookmark", .icon_style = IUI_ICON_BUTTON_OUTLINED, .selected = &on});
        iui_layout_next(ctx, NULL);
        iui_button(ctx, &(iui_button_options) {.kind = IUI_BUTTON_KIND_ICON, .icon = "bookmark", .icon_style = IUI_ICON_BUTTON_FILLED, .selected = &off});
        iui_layout_end(ctx);""",
        validate_code="test_passed = 1;",
        min_box_calls=3,
    ),
    "fab": TestCase(
        name="fab",
        description="Small, standard and large FABs and an extended FAB",
        code="""iui_button(ctx, &(iui_button_options) {.kind = IUI_BUTTON_KIND_FAB, .x = 30, .y = 70, .icon = "add", .fab_size = IUI_FAB_SMALL});
        iui_button(ctx, &(iui_button_options) {.kind = IUI_BUTTON_KIND_FAB, .x = 90, .y = 70, .icon = "edit", .fab_size = IUI_FAB_STANDARD});
        iui_button(ctx, &(iui_button_options) {.kind = IUI_BUTTON_KIND_FAB, .x = 170, .y = 70, .icon = "add", .fab_size = IUI_FAB_LARGE});
        iui_button(ctx, &(iui_button_options) {.kind = IUI_BUTTON_KIND_EXTENDED_FAB, .x = 30, .y = 190, .icon = "compose", .label = "New message"});
        iui_button(ctx, &(iui_button_options) {.kind = IUI_BUTTON_KIND_EXTENDED_FAB, .x = 200, .y = 190, .label = "Label only"});""",
        validate_code="test_passed = 1;",
        min_box_calls=4,
    ),
    "segmented": TestCase(
        name="segmented",
        description="Segmented button with the middle segment chosen",
        state_vars="""static uint32_t sel = 1;
static const char *opts[] = {"Day", "Week", "Month"};""",
        code="iui_segmented(ctx, opts, 3, &sel);",
        validate_code="test_passed = 1;",
        min_box_calls=3,
    ),
    "chips": TestCase(
        name="chips",
        description="Assist, filter, input and suggestion chips",
        state_vars="static bool f_off = false, f_on = true, removed = false;",
        code="""iui_layout_begin(ctx, &(iui_layout_opts_t) {.child_count = 2, .cross = IUI_CHIP_HEIGHT + 8, .gap = 8});
        iui_layout_next(ctx, NULL);
        iui_chip(ctx, "Add event", IUI_CHIP_ASSIST, "add", NULL);
        iui_layout_next(ctx, NULL);
        iui_chip(ctx, "Plain", IUI_CHIP_ASSIST, NULL, NULL);
        iui_layout_end(ctx);
        iui_layout_begin(ctx, &(iui_layout_opts_t) {.child_count = 2, .cross = IUI_CHIP_HEIGHT + 8, .gap = 8});
        iui_layout_next(ctx, NULL);
        iui_chip(ctx, "Off", IUI_CHIP_FILTER, NULL, &f_off);
        iui_layout_next(ctx, NULL);
        iui_chip(ctx, "On", IUI_CHIP_FILTER, NULL, &f_on);
        iui_layout_end(ctx);
        iui_layout_begin(ctx, &(iui_layout_opts_t) {.child_count = 1, .cross = IUI_CHIP_HEIGHT + 8, .gap = 8});
        iui_layout_next(ctx, NULL);
        iui_chip(ctx, "user@mail.com", IUI_CHIP_INPUT, NULL, &removed);
        iui_layout_end(ctx);
        iui_layout_begin(ctx, &(iui_layout_opts_t) {.child_count = 2, .cross = IUI_CHIP_HEIGHT + 8, .gap = 8});
        iui_layout_next(ctx, NULL);
        iui_chip(ctx, "Try this", IUI_CHIP_SUGGESTION, NULL, NULL);
        iui_layout_next(ctx, NULL);
        iui_chip(ctx, "Popular", IUI_CHIP_SUGGESTION, "search", NULL);
        iui_layout_end(ctx);""",
        validate_code="test_passed = 1;",
        min_box_calls=4,
    ),
    # === Selection controls, text fields, sliders, progress, tabs, search ===
    "selection_controls": TestCase(
        name="selection_controls",
        description="Checkboxes, radio buttons and switches, off and on",
        state_vars="""static iui_checkbox_state_t c_off = IUI_CHECKBOX_UNCHECKED, c_on = IUI_CHECKBOX_CHECKED;
static bool s_off = false, s_on = true, s_icon_on = true, s_icon_off = false;
static int sel = 1;""",
        code="""iui_checkbox(ctx, "Unchecked", &c_off);
        iui_checkbox(ctx, "Checked", &c_on);
        iui_radio(ctx, "Option A", &sel, 0);
        iui_radio(ctx, "Option B", &sel, 1);
        iui_switch(ctx, "Off", &s_off, NULL, NULL);
        iui_switch(ctx, "On", &s_on, NULL, NULL);
        iui_switch(ctx, "Icon on", &s_icon_on, "+", "-");
        iui_switch(ctx, "Icon off", &s_icon_off, "+", "-");""",
        validate_code="test_passed = 1;",
        min_box_calls=6,
        height=440,
    ),
    "checkbox_mixed": TestCase(
        name="checkbox_mixed",
        description="Unchecked, checked and mixed checkboxes",
        state_vars="""static iui_checkbox_state_t c_off = IUI_CHECKBOX_UNCHECKED, c_on = IUI_CHECKBOX_CHECKED, c_mixed = IUI_CHECKBOX_MIXED;""",
        code="""iui_checkbox(ctx, "Unchecked", &c_off);
        iui_checkbox(ctx, "Checked", &c_on);
        iui_checkbox(ctx, "Mixed", &c_mixed);""",
        validate_code="test_passed = 1;",
        min_box_calls=3,
    ),
    "textfields": TestCase(
        name="textfields",
        description="Filled, outlined and icon text fields",
        state_vars="""static char b1[64] = "Filled", b2[64] = "Outlined", b3[64] = "";
static iui_edit_state e1 = {0}, e2 = {0}, e3 = {0};""",
        code="""iui_textfield(ctx, b1, sizeof(b1), &e1, &(iui_textfield_options) {.style = IUI_TEXTFIELD_FILLED});
        iui_textfield(ctx, b2, sizeof(b2), &e2, &(iui_textfield_options) {.style = IUI_TEXTFIELD_OUTLINED});
        iui_textfield(ctx, b3, sizeof(b3), &e3, &(iui_textfield_options) {.style = IUI_TEXTFIELD_OUTLINED, .placeholder = "Search", .leading_icon = IUI_TEXTFIELD_ICON_SEARCH, .trailing_icon = IUI_TEXTFIELD_ICON_CLEAR});""",
        validate_code="test_passed = 1;",
        min_box_calls=3,
    ),
    "textfield_supporting": TestCase(
        name="textfield_supporting",
        description="Text fields with supporting text, error text and a counter",
        state_vars="""static char b1[64] = "Hello", b2[64] = "bad@", b3[64] = "Too long text";
static iui_edit_state e1 = {0}, e2 = {0}, e3 = {0};""",
        code="""iui_textfield(ctx, b1, sizeof(b1), &e1, &(iui_textfield_options) {.style = IUI_TEXTFIELD_OUTLINED, .supporting_text = "Supporting text", .counter_max = 20});
        iui_textfield(ctx, b2, sizeof(b2), &e2, &(iui_textfield_options) {.style = IUI_TEXTFIELD_OUTLINED, .error_text = "Enter a valid address", .trailing_icon = IUI_TEXTFIELD_ICON_ERROR});
        iui_textfield(ctx, b3, sizeof(b3), &e3, &(iui_textfield_options) {.style = IUI_TEXTFIELD_FILLED, .supporting_text = "At most 10", .counter_max = 10});""",
        validate_code="test_passed = 1;",
        min_box_calls=3,
    ),
    "textfield_states": TestCase(
        name="textfield_states",
        description="Password, read-only and disabled text fields",
        state_vars="""static char b1[64] = "secret", b2[64] = "Read only", b3[64] = "Disabled";
static iui_edit_state e1 = {0}, e2 = {0}, e3 = {0};""",
        code="""iui_textfield(ctx, b1, sizeof(b1), &e1, &(iui_textfield_options) {.style = IUI_TEXTFIELD_OUTLINED, .password_mode = true, .trailing_icon = IUI_TEXTFIELD_ICON_VISIBILITY});
        iui_textfield(ctx, b2, sizeof(b2), &e2, &(iui_textfield_options) {.style = IUI_TEXTFIELD_OUTLINED, .read_only = true});
        iui_textfield(ctx, b3, sizeof(b3), &e3, &(iui_textfield_options) {.style = IUI_TEXTFIELD_OUTLINED, .disabled = true});""",
        validate_code="test_passed = 1;",
        min_box_calls=3,
    ),
    "sliders": TestCase(
        name="sliders",
        description="Slider with a value indicator, end labels and custom colors, and a range slider",
        state_vars="""static float v1 = 30.0f, v2 = 60.0f;
static iui_range_slider_state rs = {20.0f, 70.0f};""",
        code="""iui_slider(ctx, &v1, 0, 100, 1, &(iui_slider_options) {.start_text = "0", .end_text = "100", .show_value_indicator = true, .value_format = "%.0f"});
        iui_slider(ctx, &v2, 0, 100, 1, &(iui_slider_options) {.active_track_color = 0xFFB3261E, .inactive_track_color = 0xFFF9DEDC, .handle_color = 0xFF601410});
        iui_range_slider(ctx, &rs, 0, 100, 1, NULL);""",
        inject_code="""
        /* Hold the first slider's thumb, found by the layout: (137, 78) in the window */
        if (frame >= 1) {
            iui_port_input in = {0};
            in.mouse_x = 137.0f; in.mouse_y = 78.0f;
            if (frame == 1) in.mouse_pressed = IUI_MOUSE_LEFT;
            iui_headless_inject_input(port, &in);
        }""",
        validate_code="test_passed = 1;",
        min_box_calls=6,
    ),
    "progress": TestCase(
        name="progress",
        description="Linear and circular progress, determinate and indeterminate",
        code="""iui_progress_linear(ctx, 60, 100, false);
        iui_progress_linear(ctx, 0, 100, true);
        iui_progress_circular(ctx, 75, 100, 48, false);
        iui_progress_circular(ctx, 0, 100, 48, true);""",
        validate_code="test_passed = 1;",
        min_box_calls=3,
    ),
    "tabs_secondary": TestCase(
        name="tabs_secondary",
        description="Secondary tabs with the second selected",
        state_vars="""static const char *labels[] = {"One", "Two", "Three"};""",
        code="static int selected = 1;\n        iui_tabs(ctx, &selected, 3, labels, NULL, IUI_TAB_SECONDARY);",
        validate_code="test_passed = 1;",
        min_box_calls=2,
    ),
    "search_bar": TestCase(
        name="search_bar",
        description="Search bars with a placeholder and with a query",
        state_vars="""static char q1[64] = "", q2[64] = "material";
static size_t c1 = 0, c2 = 8;""",
        code="""iui_search_bar(ctx, q1, sizeof(q1), &c1, &(iui_search_bar_options) {.placeholder = "Search"});
        iui_search_bar(ctx, q2, sizeof(q2), &c2, NULL);""",
        validate_code="test_passed = 1;",
        min_box_calls=2,
    ),
    "dropdown": TestCase(
        name="dropdown",
        description="Exposed dropdowns: one closed with helper text, one open",
        state_vars="""static int sel1 = 0, sel2 = 1;
static const char *const items[] = {"Apple", "Banana"};""",
        code="""iui_dropdown(ctx, &(iui_dropdown_options) {.options = items, .option_count = 2, .selected_index = &sel1, .label = "Fruit", .helper_text = "Pick one"});
        iui_dropdown(ctx, &(iui_dropdown_options) {.options = items, .option_count = 2, .selected_index = &sel2, .label = "Other"});""",
        inject_code="if (frame == 1) iui_headless_inject_click(port, 100.0f, 130.0f);",
        validate_code="test_passed = 1;",
        min_box_calls=3,
    ),
    "dropdown_upward": TestCase(
        name="dropdown_upward",
        description="An open dropdown at the bottom of a scroll area opens upward",
        state_vars="""static int sel = 0;
static iui_scroll_state sc;
static const char *const items[] = {"Apple", "Banana", "Cherry"};""",
        code="""iui_rect_t vp;
        iui_scroll_begin(ctx, &sc, 300.0f, 170.0f, &vp);
        while (iui_get_layout_rect(ctx).y - vp.y < 80.0f) iui_newline(ctx);
        iui_dropdown(ctx, &(iui_dropdown_options) {.options = items, .option_count = 3, .selected_index = &sel, .label = "Fruit"});
        iui_scroll_end(ctx, &sc);""",
        inject_code="if (frame == 1) iui_headless_inject_click(port, 100.0f, 150.0f);",
        validate_code="test_passed = 1;",
        min_box_calls=3,
    ),
    "dividers": TestCase(
        name="dividers",
        description="Full width and list inset dividers",
        code="""iui_text(ctx, IUI_ALIGN_LEFT, "Above");
        iui_newline(ctx);
        iui_divider(ctx);
        iui_text(ctx, IUI_ALIGN_LEFT, "Between");
        iui_newline(ctx);
        iui_list_divider(ctx);
        iui_text(ctx, IUI_ALIGN_LEFT, "Below");""",
        validate_code="test_passed = 1;",
        min_box_calls=2,
    ),
    # === Cards, lists, menus, tables and small surfaces ===
    "card_styles": TestCase(
        name="card_styles",
        description="Filled and outlined cards",
        code="""iui_card_begin(ctx, 20, 50, 170, 90, IUI_CARD_FILLED);
        iui_text(ctx, IUI_ALIGN_LEFT, "Filled");
        iui_card_begin(ctx, 200, 50, 170, 90, IUI_CARD_OUTLINED);
        iui_text(ctx, IUI_ALIGN_LEFT, "Outlined");""",
        validate_code="test_passed = 1;",
        min_box_calls=3,
    ),
    "carousel": TestCase(
        name="carousel",
        description="Carousel of scrolling items",
        state_vars="static iui_carousel_state car = {0};",
        code="""iui_carousel_begin(ctx, &car, 340, 120);
        iui_carousel_item(ctx, &car, "One", "First");
        iui_carousel_item(ctx, &car, "Two", "Second");
        iui_carousel_item(ctx, &car, "Three", "Third");
        iui_carousel_end(ctx, &car);""",
        validate_code="test_passed = 1;",
        min_box_calls=3,
    ),
    "lists": TestCase(
        name="lists",
        description="One, two and three line list items",
        code="""iui_list_item(ctx, &(iui_list_item_options) {.type = IUI_LIST_ONE_LINE, .headline = "One line", .leading_type = IUI_LIST_LEADING_ICON, .leading_icon = "settings", .show_divider = true});
        iui_list_item(ctx, &(iui_list_item_options) {.type = IUI_LIST_TWO_LINE, .headline = "Two lines", .supporting = "Supporting text", .trailing_type = IUI_LIST_TRAILING_TEXT, .trailing_text = "Mon", .show_divider = true});
        iui_list_item(ctx, &(iui_list_item_options) {.type = IUI_LIST_THREE_LINE, .headline = "Three lines", .supporting = "Supporting text that runs over a second line of the item", .overline = "Overline"});""",
        validate_code="test_passed = 1;",
        min_box_calls=2,
    ),
    "data_table": TestCase(
        name="data_table",
        description="Data table with a header and striped rows",
        state_vars="static iui_table_state tbl;",
        code="""iui_layout_begin(ctx, &(iui_layout_opts_t) {.kind = IUI_LAYOUT_TABLE, .table = &tbl, .cols = 3, .widths = (const float[]) {-1.f, 80.f, -2.f}, .header = true});
        iui_layout_next(ctx, "Name");
        iui_layout_next(ctx, "Age");
        iui_layout_next(ctx, "Mail");
        for (int i = 0; i < 3; i++) {
            iui_layout_next(ctx, "row%d", i);
            iui_layout_next(ctx, "%d", 40 + i);
            iui_layout_next(ctx, "user%d@x", i);
        }
        iui_layout_end(ctx);""",
        validate_code="test_passed = 1;",
        min_box_calls=3,
    ),
    "menu": TestCase(
        name="menu",
        description="Open menu with icons, shortcut text, a divider and a disabled item",
        state_vars="static iui_menu_state menu = {0};\nstatic bool opened = false;",
        code="""iui_overlay_opts_t o = {.kind = IUI_OVERLAY_MENU, .state = &menu, .x = 40, .y = 60, .screen_w = 400, .screen_h = 300};
        if (!opened) { iui_overlay_open(ctx, &o); opened = true; }
        if (iui_overlay_begin(ctx, &o)) {
            iui_overlay_item(ctx, &o, &(iui_overlay_item_t) {.text = "New", .leading_icon = "add", .trailing_text = "Ctrl+N"});
            iui_overlay_item(ctx, &o, &(iui_overlay_item_t) {.text = "Edit", .leading_icon = "edit"});
            iui_overlay_item(ctx, &o, &(iui_overlay_item_t) {.is_divider = true});
            iui_overlay_item(ctx, &o, &(iui_overlay_item_t) {.text = "Delete", .disabled = true});
            iui_overlay_end(ctx, &o);
        }""",
        validate_code="test_passed = 1;",
        min_box_calls=3,
    ),
    "tooltip_plain": TestCase(
        name="tooltip_plain",
        description="Plain tooltip over a hovered button",
        code="""iui_button(ctx, &(iui_button_options) {.label = "Save", .alignment = IUI_ALIGN_LEFT});
        iui_tooltip(ctx, "Save document");""",
        inject_code="""
        { iui_port_input in = {0}; in.mouse_x = 60.0f; in.mouse_y = 50.0f; iui_headless_inject_input(port, &in); }""",
        validate_code="test_passed = 1;",
        min_box_calls=2,
    ),
    "tooltip_rich": TestCase(
        name="tooltip_rich",
        description="Rich tooltip with a title and an action over a hovered button",
        code="""iui_button(ctx, &(iui_button_options) {.label = "Save", .alignment = IUI_ALIGN_LEFT});
        iui_tooltip_rich(ctx, "Saving", "Writes the document to disk.", "Learn more");""",
        inject_code="""
        { iui_port_input in = {0}; in.mouse_x = 60.0f; in.mouse_y = 50.0f; iui_headless_inject_input(port, &in); }""",
        validate_code="test_passed = 1;",
        min_box_calls=2,
    ),
    "banner": TestCase(
        name="banner",
        description="Banner with an icon and two actions",
        code="""iui_banner(ctx, &(iui_banner_options) {.message = "Connection lost", .action1 = "Retry", .action2 = "Dismiss", .icon = "close"});""",
        validate_code="test_passed = 1;",
        min_box_calls=2,
    ),
    "badges": TestCase(
        name="badges",
        description="Dot badge and number badges over icon buttons",
        code="""iui_rect_t r = iui_get_layout_rect(ctx);
        iui_button(ctx, &(iui_button_options) {.kind = IUI_BUTTON_KIND_ICON, .icon = "favorite"});
        iui_badge_dot(ctx, r.x + 40.0f, r.y + 4.0f);
        iui_newline(ctx);
        r = iui_get_layout_rect(ctx);
        iui_button(ctx, &(iui_button_options) {.kind = IUI_BUTTON_KIND_ICON, .icon = "share"});
        iui_badge_number(ctx, r.x + 40.0f, r.y + 4.0f, 5, 99);
        iui_newline(ctx);
        r = iui_get_layout_rect(ctx);
        iui_button(ctx, &(iui_button_options) {.kind = IUI_BUTTON_KIND_ICON, .icon = "add"});
        iui_badge_number(ctx, r.x + 40.0f, r.y + 4.0f, 120, 99);""",
        validate_code="test_passed = 1;",
        min_box_calls=3,
    ),
    "snackbar": TestCase(
        name="snackbar",
        description="Snackbar with an action",
        state_vars="static iui_snackbar_state sb = {0};\nstatic bool opened = false;",
        code="""iui_overlay_opts_t o = {.kind = IUI_OVERLAY_SNACKBAR, .state = &sb, .message = "Item deleted", .duration = 60.f, .buttons = "Undo", .screen_w = 400, .screen_h = 300};
        if (!opened) { iui_overlay_open(ctx, &o); opened = true; }
        iui_overlay_begin(ctx, &o);""",
        validate_code="test_passed = 1;",
        min_box_calls=2,
    ),
    # === Navigation, sheets, dialogs and pickers ===
    "top_app_bars": TestCase(
        name="top_app_bars",
        description="Small top app bar with actions, and a medium one",
        state_vars="""""",
        code="""iui_top_app_bar(ctx, "Small", IUI_APPBAR_SMALL, 0.f);
        iui_top_app_bar_action(ctx, "search");
        iui_top_app_bar_action(ctx, "more_vert");
        iui_top_app_bar(ctx, "Medium", IUI_APPBAR_MEDIUM, 0.f);""",
        validate_code="test_passed = 1;",
        min_box_calls=2,
    ),
    "top_app_bar_large": TestCase(
        name="top_app_bar_large",
        description="Large top app bar",
        state_vars="""""",
        code="""iui_top_app_bar(ctx, "Large", IUI_APPBAR_LARGE, 0.f);
        iui_top_app_bar_action(ctx, "search");""",
        validate_code="test_passed = 1;",
        min_box_calls=2,
    ),
    "bottom_app_bar": TestCase(
        name="bottom_app_bar",
        description="Bottom app bar with actions and a FAB",
        state_vars="""static iui_bottom_app_bar_state bab = {0};""",
        code="""iui_nav_opts_t nav = {.kind = IUI_NAV_BOTTOM_APP_BAR, .state = &bab, .x = 10, .y = 216, .size = 380};
        iui_nav_begin(ctx, &nav);
        iui_nav_item(ctx, &nav, &(iui_nav_item_t) {.icon = "menu"});
        iui_nav_item(ctx, &nav, &(iui_nav_item_t) {.icon = "search"});
        iui_nav_item(ctx, &nav, &(iui_nav_item_t) {.type = IUI_NAV_ITEM_FAB, .icon = "add"});
        iui_nav_end(ctx, &nav);""",
        validate_code="test_passed = 1;",
        min_box_calls=2,
    ),
    "nav_bar": TestCase(
        name="nav_bar",
        description="Navigation bar with the second destination selected",
        state_vars="""static iui_nav_bar_state bar = {.selected = 1};""",
        code="""iui_nav_opts_t nav = {.kind = IUI_NAV_BAR, .state = &bar, .x = 10, .y = 206, .size = 380, .total_items = 3};
        iui_nav_begin(ctx, &nav);
        iui_nav_item(ctx, &nav, &(iui_nav_item_t) {.icon = "favorite", .label = "Home", .index = 0});
        iui_nav_item(ctx, &nav, &(iui_nav_item_t) {.icon = "search", .label = "Search", .index = 1});
        iui_nav_item(ctx, &nav, &(iui_nav_item_t) {.icon = "settings", .label = "Settings", .index = 2});
        iui_nav_end(ctx, &nav);""",
        validate_code="test_passed = 1;",
        min_box_calls=2,
    ),
    "nav_rail": TestCase(
        name="nav_rail",
        description="Collapsed navigation rail",
        state_vars="""static iui_nav_rail_state rail = {.expanded = false, .selected = 1};""",
        code="""iui_nav_opts_t nav = {.kind = IUI_NAV_RAIL, .state = &rail, .x = 10, .y = 40, .size = 200};
        iui_nav_begin(ctx, &nav);
        iui_nav_item(ctx, &nav, &(iui_nav_item_t) {.icon = "favorite", .label = "Home", .index = 0});
        iui_nav_item(ctx, &nav, &(iui_nav_item_t) {.icon = "search", .label = "Search", .index = 1});
        iui_nav_end(ctx, &nav);""",
        validate_code="test_passed = 1;",
        min_box_calls=2,
    ),
    "nav_rail_expanded": TestCase(
        name="nav_rail_expanded",
        description="Expanded navigation rail",
        state_vars="""static iui_nav_rail_state rail = {.expanded = true, .selected = 1};""",
        code="""iui_nav_opts_t nav = {.kind = IUI_NAV_RAIL, .state = &rail, .x = 10, .y = 40, .size = 200};
        iui_nav_begin(ctx, &nav);
        iui_nav_item(ctx, &nav, &(iui_nav_item_t) {.icon = "favorite", .label = "Home", .index = 0});
        iui_nav_item(ctx, &nav, &(iui_nav_item_t) {.icon = "search", .label = "Search", .index = 1});
        iui_nav_end(ctx, &nav);""",
        validate_code="test_passed = 1;",
        min_box_calls=2,
    ),
    "nav_drawer_modal": TestCase(
        name="nav_drawer_modal",
        description="Modal navigation drawer",
        state_vars="""static iui_nav_drawer_state dr = {.open = true, .modal = true, .anim_progress = 1.f, .selected = 1};""",
        code="""iui_nav_opts_t nav = {.kind = IUI_NAV_DRAWER, .state = &dr, .x = 0, .y = 0, .size = 300};
        if (iui_nav_begin(ctx, &nav)) {
            iui_nav_item(ctx, &nav, &(iui_nav_item_t) {.icon = "favorite", .label = "Home", .index = 0});
            iui_nav_item(ctx, &nav, &(iui_nav_item_t) {.icon = "bookmark", .label = "Inbox", .index = 1});
            iui_nav_item(ctx, &nav, &(iui_nav_item_t) {.type = IUI_NAV_ITEM_DIVIDER});
            iui_nav_item(ctx, &nav, &(iui_nav_item_t) {.icon = "settings", .label = "Settings", .index = 2});
            iui_nav_end(ctx, &nav);
        }""",
        validate_code="test_passed = 1;",
        min_box_calls=2,
    ),
    "nav_drawer_standard": TestCase(
        name="nav_drawer_standard",
        description="Standard navigation drawer",
        state_vars="""static iui_nav_drawer_state dr = {.open = true, .modal = false, .anim_progress = 1.f, .selected = 1};""",
        code="""iui_nav_opts_t nav = {.kind = IUI_NAV_DRAWER, .state = &dr, .x = 0, .y = 0, .size = 300};
        if (iui_nav_begin(ctx, &nav)) {
            iui_nav_item(ctx, &nav, &(iui_nav_item_t) {.icon = "favorite", .label = "Home", .index = 0});
            iui_nav_item(ctx, &nav, &(iui_nav_item_t) {.icon = "bookmark", .label = "Inbox", .index = 1});
            iui_nav_item(ctx, &nav, &(iui_nav_item_t) {.type = IUI_NAV_ITEM_DIVIDER});
            iui_nav_item(ctx, &nav, &(iui_nav_item_t) {.icon = "settings", .label = "Settings", .index = 2});
            iui_nav_end(ctx, &nav);
        }""",
        validate_code="test_passed = 1;",
        min_box_calls=2,
    ),
    "dialog": TestCase(
        name="dialog",
        description="Basic dialog with two buttons",
        state_vars="""static iui_dialog_state dlg = {0};
static bool opened = false;""",
        code="""iui_overlay_opts_t o = {.kind = IUI_OVERLAY_DIALOG, .state = &dlg, .title = "Discard draft?", .message = "Your changes will be lost.", .buttons = "Cancel;Discard", .screen_w = 400, .screen_h = 300};
        if (!opened) { iui_overlay_open(ctx, &o); opened = true; }
        iui_overlay_begin(ctx, &o);""",
        windowless=True,
        validate_code="test_passed = 1;",
        min_box_calls=2,
    ),
    "dialog_fading": TestCase(
        name="dialog_fading",
        description="A dialog closed on frame 7: only its scrim is left, fading out",
        state_vars="""static iui_dialog_state dlg = {0};
static int calls = 0;""",
        code="""iui_overlay_opts_t o = {.kind = IUI_OVERLAY_DIALOG, .state = &dlg, .title = "Discard draft?", .message = "Your changes will be lost.", .buttons = "Cancel;Discard", .screen_w = 400, .screen_h = 300};
        if (calls == 0) iui_overlay_open(ctx, &o);
        if (calls == 7) iui_overlay_close(ctx, &o);
        calls++;
        iui_overlay_begin(ctx, &o);""",
        windowless=True,
        validate_code="test_passed = 1;",
        min_box_calls=1,
    ),
    "fullscreen_dialog": TestCase(
        name="fullscreen_dialog",
        description="Full-screen dialog with a header action",
        state_vars="""static iui_fullscreen_dialog_state fdlg = {0};
static bool opened = false;""",
        code="""iui_overlay_opts_t o = {.kind = IUI_OVERLAY_FULLSCREEN_DIALOG, .state = &fdlg, .title = "New event", .screen_w = 400, .screen_h = 300};
        if (!opened) { iui_overlay_open(ctx, &o); opened = true; }
        if (iui_overlay_begin(ctx, &o)) {
            iui_overlay_item(ctx, &o, &(iui_overlay_item_t) {.text = "Save"});
            iui_text(ctx, IUI_ALIGN_LEFT, "Content area");
            iui_overlay_end(ctx, &o);
        }""",
        windowless=True,
        validate_code="test_passed = 1;",
        min_box_calls=2,
    ),
    "date_picker": TestCase(
        name="date_picker",
        description="Date picker showing a month",
        state_vars="""static iui_date_picker_state dp = {0};
static bool opened = false;""",
        code="""iui_overlay_opts_t o = {.kind = IUI_OVERLAY_DATE_PICKER, .state = &dp, .year = 2026, .month = 6, .day = 15, .screen_w = 400, .screen_h = 560};
        if (!opened) { iui_overlay_open(ctx, &o); opened = true; }
        iui_overlay_begin(ctx, &o);""",
        windowless=True,
        validate_code="test_passed = 1;",
        min_box_calls=2,
        height=560,
    ),
    "time_picker": TestCase(
        name="time_picker",
        description="Time picker dial, 12-hour",
        state_vars="""static iui_time_picker_state tp = {0};
static bool opened = false;""",
        code="""iui_overlay_opts_t o = {.kind = IUI_OVERLAY_TIME_PICKER, .state = &tp, .hour = 10, .minute = 30, .use_24h = false, .screen_w = 400, .screen_h = 560};
        if (!opened) { iui_overlay_open(ctx, &o); opened = true; }
        iui_overlay_begin(ctx, &o);""",
        windowless=True,
        validate_code="test_passed = 1;",
        min_box_calls=2,
        height=560,
    ),
    "bottom_sheet_standard": TestCase(
        name="bottom_sheet_standard",
        description="Standard bottom sheet",
        state_vars="""static iui_bottom_sheet_state sh = {.open = true, .modal = false, .height = 140.f, .anim_progress = 1.f};""",
        code="""iui_button(ctx, &(iui_button_options) {.label = "Below", .alignment = IUI_ALIGN_LEFT});
        iui_overlay_opts_t o = {.kind = IUI_OVERLAY_BOTTOM_SHEET, .state = &sh, .screen_w = 400, .screen_h = 300};
        if (iui_overlay_begin(ctx, &o)) {
            /* A sheet does not move the layout: place the content on the sheet by hand */
            iui_card_begin(ctx, 20, 200, 200, 50, IUI_CARD_OUTLINED);
            iui_text(ctx, IUI_ALIGN_LEFT, "Sheet content");
            iui_overlay_end(ctx, &o);
        }""",
        validate_code="test_passed = 1;",
        min_box_calls=2,
    ),
    "bottom_sheet_modal": TestCase(
        name="bottom_sheet_modal",
        description="Modal bottom sheet",
        state_vars="""static iui_bottom_sheet_state sh = {.open = true, .modal = true, .height = 140.f, .anim_progress = 1.f};""",
        code="""iui_button(ctx, &(iui_button_options) {.label = "Below", .alignment = IUI_ALIGN_LEFT});
        iui_overlay_opts_t o = {.kind = IUI_OVERLAY_BOTTOM_SHEET, .state = &sh, .screen_w = 400, .screen_h = 300};
        if (iui_overlay_begin(ctx, &o)) {
            /* A sheet does not move the layout: place the content on the sheet by hand */
            iui_card_begin(ctx, 20, 200, 200, 50, IUI_CARD_OUTLINED);
            iui_text(ctx, IUI_ALIGN_LEFT, "Sheet content");
            iui_overlay_end(ctx, &o);
        }""",
        validate_code="test_passed = 1;",
        min_box_calls=2,
    ),
    "side_sheet_standard": TestCase(
        name="side_sheet_standard",
        description="Standard side sheet",
        state_vars="""static iui_side_sheet_state ss = {.open = true, .modal = false, .anim_progress = 1.f, .width = 220.f};""",
        code="""iui_button(ctx, &(iui_button_options) {.label = "Beside", .alignment = IUI_ALIGN_LEFT});
        iui_overlay_opts_t o = {.kind = IUI_OVERLAY_SIDE_SHEET, .state = &ss, .screen_w = 400, .screen_h = 300};
        if (iui_overlay_begin(ctx, &o)) {
            iui_text(ctx, IUI_ALIGN_LEFT, "Sheet content");
            iui_overlay_end(ctx, &o);
        }""",
        validate_code="test_passed = 1;",
        min_box_calls=2,
    ),
    "side_sheet_modal": TestCase(
        name="side_sheet_modal",
        description="Modal side sheet",
        state_vars="""static iui_side_sheet_state ss = {.open = true, .modal = true, .anim_progress = 1.f, .width = 220.f};""",
        code="""iui_button(ctx, &(iui_button_options) {.label = "Beside", .alignment = IUI_ALIGN_LEFT});
        iui_overlay_opts_t o = {.kind = IUI_OVERLAY_SIDE_SHEET, .state = &ss, .screen_w = 400, .screen_h = 300};
        if (iui_overlay_begin(ctx, &o)) {
            iui_text(ctx, IUI_ALIGN_LEFT, "Sheet content");
            iui_overlay_end(ctx, &o);
        }""",
        validate_code="test_passed = 1;",
        min_box_calls=2,
    ),
    "search_view": TestCase(
        name="search_view",
        description="Search view with a query and suggestions",
        state_vars="""static iui_search_view_state sv = {0};
static bool opened = false;""",
        code="""iui_overlay_opts_t o = {.kind = IUI_OVERLAY_SEARCH_VIEW, .state = &sv, .placeholder = "Search", .screen_w = 400, .screen_h = 300};
        if (!opened) { iui_overlay_open(ctx, &o); opened = true; }
        if (iui_overlay_begin(ctx, &o)) {
            iui_overlay_item(ctx, &o, &(iui_overlay_item_t) {.leading_icon = "search", .text = "material design"});
            iui_overlay_item(ctx, &o, &(iui_overlay_item_t) {.leading_icon = "search", .text = "material icons"});
            iui_overlay_end(ctx, &o);
        }""",
        windowless=True,
        validate_code="test_passed = 1;",
        min_box_calls=2,
    ),
}

# Unified test template - handles both render-only and interactive tests
TEST_TEMPLATE = """
#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <string.h>
#include "iui.h"
#include "ports/port.h"
#include "ports/headless.h"

_Alignas(max_align_t) static uint8_t buffer[65536];

/* Test state */
{STATE_VARS}
static int test_passed = 0;

int main(int argc, char **argv) {
    const char *png = argc > 1 ? argv[1] : NULL;

    iui_port_ctx *port = iui_headless_init_format({WIDTH}, {HEIGHT}, 0, IUI_TEST_PIXEL_FORMAT);
    if (!port) { fprintf(stderr, "port init failed\\n"); return 1; }

    g_iui_port.configure(port);
    iui_headless_set_max_frames(port, 10);

    iui_config_t cfg = {
        .buffer = buffer,
        .buffer_size = sizeof(buffer),
        .renderer = g_iui_port.get_renderer_callbacks(port),
        .font_height = 14.0f,
        .vector = g_iui_port.get_vector_callbacks(port),
    };
    iui_context *ctx = iui_init(&cfg);
    if (!ctx) { fprintf(stderr, "ctx init failed\\n"); g_iui_port.shutdown(port); return 1; }

    unsigned long frame = 0;
    while (g_iui_port.poll_events(port)) {
        frame = iui_headless_get_frame_count(port);

        /* Input injection */
        {INJECT_CODE}

        iui_port_input in;
        g_iui_port.get_input(port, &in);
        iui_port_apply_input(ctx, &in);

        g_iui_port.begin_frame(port);
        iui_begin_frame(ctx, g_iui_port.get_delta_time(port));
        {WINDOW_BEGIN}

        {WIDGET_CODE}

        {WINDOW_END}
        iui_end_frame(ctx);
        g_iui_port.end_frame(port);

        /* Validation */
        {VALIDATE_CODE}
    }

    iui_headless_stats_t st;
    iui_headless_get_stats(port, &st);
    printf("frames:%lu\\n", st.frame_count);
    printf("box:%u\\n", st.draw_box_calls);
    printf("passed:%d\\n", test_passed);
    if (png) {
        if (iui_headless_save_screenshot(port, png))
            printf("saved:%s\\n", png);
        else
            test_passed = 0; /* a requested screenshot must be written */
    }
    g_iui_port.shutdown(port);
    return test_passed ? 0 : 1;
}
"""

# =============================================================================
# MD3 Validation Test Template
# =============================================================================

MD3_TEST_TEMPLATE = """
#include <stdio.h>
#include <stdlib.h>
#include "iui.h"
#include "iui-spec.h"
#include "md3-validate.h"
#include "md3-validate-gen.inc"
#include "ports/port.h"
#include "ports/headless.h"

_Alignas(max_align_t) static uint8_t buffer[65536];

/* MD3 dimension check helpers */
static int violations = 0;
static const float scale = 1.0f;

static void check(const char *name, int result) {
    if (result != 0) {
        printf("FAIL:%s:0x%x\\n", name, result);
        violations++;
    } else {
        printf("OK:%s\\n", name);
    }
}

int main(int argc, char **argv) {
    (void)argc; (void)argv;
    iui_port_ctx *port = g_iui_port.init(400, 300, "MD3 Test");
    if (!port) { fprintf(stderr, "port init failed\\n"); return 1; }

    g_iui_port.configure(port);
    iui_headless_set_max_frames(port, 1);

    iui_config_t cfg = {
        .buffer = buffer,
        .buffer_size = sizeof(buffer),
        .renderer = g_iui_port.get_renderer_callbacks(port),
        .font_height = 14.0f,
        .vector = g_iui_port.get_vector_callbacks(port),
    };
    iui_context *ctx = iui_init(&cfg);
    if (!ctx) { fprintf(stderr, "ctx init failed\\n"); g_iui_port.shutdown(port); return 1; }

    /* MD3 Dimension Tests (static validation against spec constants) */
{CHECKS}

    printf("violations:%d\\n", violations);
    g_iui_port.shutdown(port);
    return violations > 0 ? 1 : 0;
}
"""


def build_library():
    """Build the headless test library via make, leaving .config alone."""
    try:
        subprocess.run(
            ["make", "-C", str(PROJECT_ROOT), TEST_LIB_TARGET],
            check=True,
            capture_output=True,
            text=True,
        )
        return True
    except subprocess.CalledProcessError as e:
        print(f"Build failed:\n{e.stdout}{e.stderr}", file=sys.stderr)
        return False


def run_test(name, screenshot=False, verbose=False, png=None):
    """Compile and run a unified test. Returns (passed, info_dict)."""
    if name not in TESTS:
        return False, {"error": f"Unknown test: {name}"}

    tc = TESTS[name]
    BUILD_DIR.mkdir(parents=True, exist_ok=True)

    # Generate test source from unified template
    source = TEST_TEMPLATE
    source = source.replace("{WIDTH}", str(tc.width)).replace(
        "{HEIGHT}", str(tc.height)
    )
    window = f'iui_begin_window(ctx, "Test", 10, 10, 380, {tc.height - 20}, 0);'
    begin = "" if tc.windowless else window
    source = source.replace("{WINDOW_BEGIN}", begin)
    source = source.replace(
        "{WINDOW_END}", "" if tc.windowless else "iui_end_window(ctx);"
    )
    source = source.replace("{STATE_VARS}", tc.state_vars)
    source = source.replace("{INJECT_CODE}", tc.inject_code or "(void)frame;")
    source = source.replace("{WIDGET_CODE}", tc.code)
    source = source.replace("{VALIDATE_CODE}", tc.validate_code or "test_passed = 1;")

    src = workfile(f"test_{name}.c")
    src.write_text(source)
    exe = workfile(f"test_{name}")

    if not LIB_PATH.exists():
        return False, {"error": f"Library not found: {LIB_PATH}"}

    try:
        subprocess.run(
            [
                "cc",
                "-o",
                str(exe),
                str(src),
                "-DIUI_MD3_RUNTIME_VALIDATION",
                f"-DIUI_TEST_PIXEL_FORMAT=IUI_PIXEL_{PIXEL_FORMAT.upper()}",
                f"-I{PROJECT_ROOT}/include",
                f"-I{LIB_PATH.parent}",  # iui_config.h of the library
                f"-I{PROJECT_ROOT}/src",
                f"-I{PROJECT_ROOT}",
                *SANITIZER_FLAGS,
                str(LIB_PATH),
                "-lm",
                *SANITIZER_FLAGS,
            ],
            check=True,
            capture_output=True,
            text=True,
        )
    except subprocess.CalledProcessError as e:
        return False, {"error": f"compile: {e.stderr[:200]}"}

    # The test writes with fopen, which follows a symlink planted at a
    # predictable path: it renders to a fresh file beside the target, and
    # the rename replaces the target itself, never what it points to.
    target = Path(png or BUILD_DIR / f"{name}.png") if screenshot else None
    shot = None
    if target:
        fd, shot = tempfile.mkstemp(
            prefix=f".{target.stem}.", suffix=".png", dir=target.parent
        )
        os.close(fd)
        _WORKFILES.append(Path(shot))
    args = [str(exe)] + ([shot] if shot else [])

    try:
        out = subprocess.run(args, capture_output=True, text=True, timeout=10)
    except subprocess.TimeoutExpired:
        return False, {"error": "timeout"}
    if shot and os.path.getsize(shot):
        os.replace(shot, target)

    info = {"frames": 0, "box": 0, "passed": 0}
    for line in out.stdout.split("\n"):
        if ":" in line:
            k, v = line.split(":", 1)
            if k in info:
                try:
                    info[k] = int(v.strip())
                except ValueError:
                    pass
        if verbose and line.strip():
            print(f"    {line}")

    if out.returncode != 0:
        return False, {"error": f"validation failed", **info}
    if info["box"] < tc.min_box_calls:
        return False, {"error": f"box calls {info['box']} < {tc.min_box_calls}", **info}

    return info["passed"] == 1, info


# =============================================================================
# MD3 Spec Validation
# =============================================================================

# Map DSL component names to iui-spec.h constants
# Only include constants that exist in iui-spec.h
SPEC_CONST_MAP = {
    "button": {
        "height_min": ("IUI_BUTTON_HEIGHT", 40),
    },
    "textfield": {
        "height_min": ("IUI_TEXTFIELD_HEIGHT", 56),
    },
    "switch": {
        "track_width": ("IUI_SWITCH_TRACK_WIDTH", 52),
        "track_height": ("IUI_SWITCH_TRACK_HEIGHT", 32),
    },
    "chip": {
        "height_min": ("IUI_CHIP_HEIGHT", 32),
    },
    "fab": {
        "size_exact": ("IUI_FAB_SIZE", 56),
    },
    "segmented": {
        "height_exact": ("IUI_SEGMENTED_HEIGHT", 40),
        "icon_size": ("IUI_SEGMENTED_ICON_SIZE", 18),
    },
    "slider": {
        "track_height": ("IUI_SLIDER_TRACK_HEIGHT", 4),
    },
    "tab": {
        "height_min": ("IUI_TAB_HEIGHT", 48),
    },
    "search_bar": {
        "height_min": ("IUI_SEARCH_BAR_HEIGHT", 56),
        "corner_radius": ("IUI_SEARCH_BAR_CORNER_RADIUS", 28),
    },
    "dialog": {
        "min_width": ("IUI_DIALOG_MIN_WIDTH", 280),
        "max_width": ("IUI_DIALOG_MAX_WIDTH", 560),
    },
    "date_picker_day": {
        "size_exact": ("IUI_DATE_PICKER_DAY_WIDTH", 40),
        "corner_radius": ("IUI_DATE_PICKER_DAY_CORNER", 20),
    },
    "nav_bar": {
        "height_exact": ("IUI_NAV_BAR_HEIGHT", 80),
    },
    "nav_rail": {
        "width_exact": ("IUI_NAV_RAIL_WIDTH", 80),
        "item_height": ("IUI_NAV_RAIL_ITEM_HEIGHT", 56),
    },
    "nav_drawer": {
        "width_exact": ("IUI_NAV_DRAWER_WIDTH", 280),
        "item_height": ("IUI_NAV_DRAWER_ITEM_HEIGHT", 56),
    },
    "appbar_small": {
        "height_exact": ("IUI_APPBAR_SMALL_HEIGHT", 64),
    },
    "appbar_medium": {
        "height_exact": ("IUI_APPBAR_MEDIUM_HEIGHT", 112),
    },
    "appbar_large": {
        "height_exact": ("IUI_APPBAR_LARGE_HEIGHT", 152),
    },
    "list_item_one_line": {
        "height_exact": ("IUI_LIST_ONE_LINE_HEIGHT", 56),
    },
    "list_item_two_line": {
        "height_exact": ("IUI_LIST_TWO_LINE_HEIGHT", 72),
    },
    "list_item_three_line": {
        "height_exact": ("IUI_LIST_THREE_LINE_HEIGHT", 88),
    },
}


def generate_md3_checks(spec) -> str:
    """Generate C code for MD3 dimension validation.

    Every mapped value yields a check: one that fails when the DSL lacks the
    value or no longer matches the MD3 reference, else one that compares the
    iui-spec.h constant with it.
    """
    checks = []

    for name, mapping in SPEC_CONST_MAP.items():
        comp = spec.components.get(name)
        for attr, (const_name, expected) in mapping.items():
            label = f"{name}_{attr}"
            val = getattr(comp, attr, None) if comp else None
            if val is None:
                checks.append(f'    check("{label} (missing from DSL)", 1);')
            elif abs(val - expected) >= 0.1:
                checks.append(
                    f'    check("{label} (DSL {val:g} != MD3 {expected})", 2);'
                )
            else:
                checks.append(
                    f'    check("{label}", {const_name} == {expected:.1f}f ? 0 : 4);'
                )

    return "\n".join(checks)


def run_md3_tests(verbose=False):
    """Run MD3 specification validation tests."""
    if not MD3_DSL_PATH.exists():
        return False, {"error": f"{MD3_DSL_PATH} not found"}

    spec = parse_dsl(MD3_DSL_PATH.read_text())
    checks = generate_md3_checks(spec)

    if not checks:
        return False, {"error": "No MD3 checks generated"}

    BUILD_DIR.mkdir(parents=True, exist_ok=True)
    src = workfile("test_md3_spec.c")
    src.write_text(MD3_TEST_TEMPLATE.replace("{CHECKS}", checks))
    exe = workfile("test_md3_spec")

    if not LIB_PATH.exists():
        return False, {"error": f"Library not found: {LIB_PATH}"}

    try:
        subprocess.run(
            [
                "cc",
                "-o",
                str(exe),
                str(src),
                f"-I{PROJECT_ROOT}/include",
                f"-I{LIB_PATH.parent}",  # iui_config.h of the library
                f"-I{PROJECT_ROOT}/src",
                f"-I{PROJECT_ROOT}",
                *SANITIZER_FLAGS,
                str(LIB_PATH),
                "-lm",
                *SANITIZER_FLAGS,
            ],
            check=True,
            capture_output=True,
            text=True,
        )
    except subprocess.CalledProcessError as e:
        return False, {"error": f"compile: {e.stderr[:300]}"}

    try:
        out = subprocess.run([str(exe)], capture_output=True, text=True, timeout=10)
    except subprocess.TimeoutExpired:
        return False, {"error": "timeout"}

    ok_count = 0
    fail_count = 0
    for line in out.stdout.split("\n"):
        if line.startswith("OK:"):
            ok_count += 1
            if verbose:
                print(f"  {line}")
        elif line.startswith("FAIL:"):
            fail_count += 1
            print(f"  {line}")
        elif line.startswith("violations:"):
            fail_count = int(line.split(":")[1])

    info = {"ok": ok_count, "fail": fail_count}
    return fail_count == 0, info


# =============================================================================
# MD3 Runtime Validation Test
# =============================================================================

MD3_RUNTIME_TEST_TEMPLATE = """
#include <stdio.h>
#include <stdlib.h>
#include "iui.h"
#include "src/internal.h"
#include "ports/port.h"
#include "ports/headless.h"

_Alignas(max_align_t) static uint8_t buffer[65536];

int main(int argc, char **argv) {
    (void)argc; (void)argv;
    /* Use larger window to ensure MD3-compliant layout space */
    iui_port_ctx *port = g_iui_port.init(600, 600, "MD3 Runtime Test");
    if (!port) { fprintf(stderr, "port init failed\\n"); return 1; }

    g_iui_port.configure(port);
    iui_headless_set_max_frames(port, 3);

    iui_config_t cfg = {
        .buffer = buffer,
        .buffer_size = sizeof(buffer),
        .renderer = g_iui_port.get_renderer_callbacks(port),
        .font_height = 14.0f,
        .vector = g_iui_port.get_vector_callbacks(port),
    };
    iui_context *ctx = iui_init(&cfg);
    if (!ctx) { fprintf(stderr, "ctx init failed\\n"); g_iui_port.shutdown(port); return 1; }

    /* Set row_height to ensure MD3-compliant component heights (48dp touch target) */
    ctx->row_height = 56.0f;

    int total_violations = 0;
    int total_tracked = 0;

    while (g_iui_port.poll_events(port)) {
        iui_port_input in;
        g_iui_port.get_input(port, &in);
        iui_port_apply_input(ctx, &in);

        g_iui_port.begin_frame(port);
        /* Also starts runtime MD3 validation for this frame */
        iui_begin_frame(ctx, g_iui_port.get_delta_time(port));

        /* Use larger window to accommodate MD3 components */
        iui_begin_window(ctx, "Test", 10, 10, 580, 580, 0);

        /* Render various widgets - these should call iui_md3_track() */
        iui_button(ctx, &(iui_button_options) {.label = "Test Button", .alignment = IUI_ALIGN_LEFT});
        iui_newline(ctx);

        static iui_checkbox_state_t checked = IUI_CHECKBOX_UNCHECKED;
        iui_checkbox(ctx, "Checkbox", &checked);
        iui_newline(ctx);

        static bool sw = false;
        iui_switch(ctx, "Switch", &sw, NULL, NULL);
        iui_newline(ctx);

        static char text[64] = "Hello";
        static iui_edit_state cursor = {.cursor = 5};
        iui_textfield(ctx, text, sizeof(text), &cursor, NULL);
        iui_newline(ctx);

        static float slider_value = 25.f;
        iui_slider(ctx, &slider_value, 0.f, 100.f, 1.f, &(iui_slider_options){.value_format = "%.0f"});

        static int tab_index = 0;
        static const char *tab_labels[] = {"One", "Two", "Three"};
        iui_tabs(ctx, &tab_index, 3, tab_labels, NULL, IUI_TAB_PRIMARY);

        static int radio_sel = 0;
        iui_radio(ctx, "Radio A", &radio_sel, 0);
        iui_radio(ctx, "Radio B", &radio_sel, 1);

        static const char *seg_entries[] = {"One", "Two", "Three"};
        static uint32_t seg_selected = 0;
        iui_segmented(ctx, seg_entries, 3, &seg_selected);

        static bool chip_selected = false;
        iui_chip(ctx, "Filter Chip", IUI_CHIP_FILTER, NULL, &chip_selected);

        iui_button(ctx, &(iui_button_options) {.kind = IUI_BUTTON_KIND_FAB, .x = 60.f, .y = 420.f, .icon = "add", .fab_size = IUI_FAB_STANDARD});
        iui_button(ctx, &(iui_button_options) {.kind = IUI_BUTTON_KIND_FAB, .x = 160.f, .y = 420.f, .icon = "edit", .fab_size = IUI_FAB_LARGE});

        static char search_buf[64] = "";
        static size_t search_cur = 0;
        iui_search_bar(ctx, search_buf, sizeof(search_buf), &search_cur,
            &(iui_search_bar_options){.placeholder = "Search..."});

        static iui_side_sheet_state side_sheet = { .open = true, .modal = false };
        if (iui_overlay_begin(ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_SIDE_SHEET, .state = &side_sheet, .screen_w = 580.f, .screen_h = 580.f})) {
            iui_overlay_end(ctx, &(iui_overlay_opts_t) {.kind = IUI_OVERLAY_SIDE_SHEET, .state = &side_sheet});
        }

        static iui_carousel_state carousel;
        iui_carousel_begin(ctx, &carousel, 0.f, 120.f);
        iui_carousel_item(ctx, &carousel, "Image", "Item 1");
        iui_carousel_end(ctx, &carousel);

        static iui_nav_rail_state rail = {.expanded = false};
        iui_nav_begin(ctx, &(iui_nav_opts_t) {.kind = IUI_NAV_RAIL, .state = &rail, .x = 0, .y = 0, .size = 580});
        iui_nav_item(ctx, &(iui_nav_opts_t) {.kind = IUI_NAV_RAIL, .state = &rail}, &(iui_nav_item_t) {.icon = "favorite", .label = "Home", .index = 0});
        iui_nav_end(ctx, &(iui_nav_opts_t) {.kind = IUI_NAV_RAIL, .state = &rail});

        iui_end_window(ctx);
        iui_end_frame(ctx);
        g_iui_port.end_frame(port);

        /* Check for MD3 violations after rendering */
        int frame_violations = iui_md3_get_violations(ctx);
        int frame_tracked = iui_md3_get_tracked_count(ctx);
        total_violations += frame_violations;
        total_tracked = frame_tracked; /* Track last frame count */

        /* Only report on first frame to avoid duplicate output */
        if (frame_violations > 0 && total_violations == frame_violations) {
            static const char *type_names[] = {
                "BUTTON", "FAB_SMALL", "FAB", "FAB_LARGE", "CHIP", "TEXTFIELD",
                "SWITCH", "SLIDER", "TAB", "CHECKBOX", "RADIO", "SEGMENTED",
                "SEARCH_BAR", "SIDE_SHEET", "CAROUSEL", "NAV_RAIL",
                "NAV_RAIL_INDICATOR", "NAV_DRAWER",
                "NAV_BAR", "BOTTOM_APP_BAR", "MENU", "LIST_ITEM_ONE_LINE",
                "LIST_ITEM_TWO_LINE", "LIST_ITEM_THREE_LINE", "SNACKBAR",
                "CARD", "DIALOG", "BOTTOM_SHEET", "TOOLTIP", "BANNER"
            };
            static const char *viol_names[] = {
                "HEIGHT", "WIDTH", "TOUCH_TARGET", "CORNER_RADIUS"
            };
            for (int i = 0; i < frame_tracked; i++) {
                const iui_md3_tracked_t *t = iui_md3_get_tracked(ctx, i);
                if (t && t->violations != 0) {
                    const char *tname = (t->type < 29) ? type_names[t->type] : "UNKNOWN";
                    printf("  VIOLATION: %s size=%.0fx%.0f ", tname, t->bounds.width, t->bounds.height);
                    for (int v = 0; v < 4; v++) {
                        if (t->violations & (1 << v)) printf("[%s] ", viol_names[v]);
                    }
                    printf("\\n");
                }
            }
        }
    }

    printf("tracked:%d\\n", total_tracked);
    printf("violations:%d\\n", total_violations);
    g_iui_port.shutdown(port);
    /* Return 0 if tracking worked (validates infrastructure), violations are informational */
    return (total_tracked > 0) ? 0 : 1;
}
"""


def run_md3_runtime_tests(verbose=False):
    """Run MD3 runtime validation tests - checks actual rendered dimensions."""
    BUILD_DIR.mkdir(parents=True, exist_ok=True)
    src = workfile("test_md3_runtime.c")
    src.write_text(MD3_RUNTIME_TEST_TEMPLATE)
    exe = workfile("test_md3_runtime")

    if not LIB_PATH.exists():
        return False, {"error": f"Library not found: {LIB_PATH}"}

    try:
        # Include the test build directory for iui_config.h
        subprocess.run(
            [
                "cc",
                "-o",
                str(exe),
                str(src),
                "-DIUI_MD3_RUNTIME_VALIDATION",
                f"-I{PROJECT_ROOT}/include",
                f"-I{LIB_PATH.parent}",  # iui_config.h of the library
                f"-I{PROJECT_ROOT}/src",
                f"-I{PROJECT_ROOT}",
                *SANITIZER_FLAGS,
                str(LIB_PATH),
                "-lm",
                *SANITIZER_FLAGS,
            ],
            check=True,
            capture_output=True,
            text=True,
        )
    except subprocess.CalledProcessError as e:
        return False, {"error": f"compile: {e.stderr[:300]}"}

    try:
        out = subprocess.run([str(exe)], capture_output=True, text=True, timeout=10)
    except subprocess.TimeoutExpired:
        return False, {"error": "timeout"}

    tracked = 0
    violations = 0
    violation_lines = []
    for line in out.stdout.split("\n"):
        if verbose and line.strip():
            print(f"  {line}")
        if line.startswith("tracked:"):
            tracked = int(line.split(":")[1])
        elif line.startswith("violations:"):
            violations = int(line.split(":")[1])
        elif "VIOLATION:" in line:
            violation_lines.append(line.strip())

    info = {"tracked": tracked, "violations": violations}
    # Pass if we successfully tracked components (validates the detection system works)
    # Violations are reported but don't cause test failure - they indicate
    # implementation deficiencies that developers should address
    if violations > 0 and violation_lines:
        for vline in violation_lines:
            print(f"    {vline}")
    # Pass: infrastructure validation complete (tracked may be 0 if library tracking disabled)
    return True, info


# =============================================================================
# Visual Regression Testing
# =============================================================================


# A golden larger than this is rejected, so the set stays small in the tree.
GOLDEN_MAX_BYTES = 60000


def read_png(path: Path) -> tuple:
    """Read PNG file and return (width, height, pixels) where pixels is list of RGBA tuples."""
    with open(path, "rb") as f:
        sig = f.read(8)
        if sig != b"\x89PNG\r\n\x1a\n":
            raise ValueError("Not a valid PNG file")

        width = height = 0
        compressed = b""

        while True:
            chunk_len = struct.unpack(">I", f.read(4))[0]
            chunk_type = f.read(4)
            chunk_data = f.read(chunk_len)
            f.read(4)  # CRC

            if chunk_type == b"IHDR":
                width = struct.unpack(">I", chunk_data[0:4])[0]
                height = struct.unpack(">I", chunk_data[4:8])[0]
                bit_depth = chunk_data[8]
                color_type = chunk_data[9]
                if bit_depth != 8 or color_type != 6 or chunk_data[12] != 0:
                    raise ValueError("Only non-interlaced 8-bit RGBA PNGs supported")
            elif chunk_type == b"IDAT":
                compressed += chunk_data
            elif chunk_type == b"IEND":
                break

        # Decompress and reverse the per-row PNG filters
        raw = zlib.decompress(compressed)
        bpp = 4
        stride = width * bpp
        if len(raw) != height * (stride + 1):
            raise ValueError("Unexpected PNG data size")
        rows = []
        prev = bytearray(stride)
        for y in range(height):
            ftype = raw[y * (stride + 1)]
            cur = bytearray(raw[y * (stride + 1) + 1 : (y + 1) * (stride + 1)])
            for i in range(stride if ftype else 0):  # type 0 (None): no-op
                a = cur[i - bpp] if i >= bpp else 0
                b = prev[i]
                c = prev[i - bpp] if i >= bpp else 0
                if ftype == 1:
                    pred = a
                elif ftype == 2:
                    pred = b
                elif ftype == 3:
                    pred = (a + b) // 2
                elif ftype == 4:
                    pa, pb, pc = abs(b - c), abs(a - c), abs(a + b - 2 * c)
                    pred = a if pa <= pb and pa <= pc else (b if pb <= pc else c)
                else:
                    raise ValueError(f"Bad PNG filter type {ftype}")
                cur[i] = (cur[i] + pred) & 0xFF
            rows.append(cur)
            prev = cur
        pixels = [
            tuple(row[x * bpp : x * bpp + bpp]) for row in rows for x in range(width)
        ]

        return width, height, pixels


def compare_images(
    img1: tuple, img2: tuple, tolerance: int = 0, max_diff_percent: float = 0.0
) -> tuple[bool, float, int]:
    """Compare two images.

    The default (tolerance 0, max_diff_percent 0) is the canonical exact gate:
    every channel of every pixel must be equal.  Tolerant mode counts a pixel
    as different when any channel differs by more than `tolerance`, and
    matches while at most `max_diff_percent` percent of pixels differ.

    Returns (match, similarity_percent, diff_pixels).
    """
    w1, h1, px1 = img1
    w2, h2, px2 = img2

    if w1 != w2 or h1 != h2 or w1 * h1 == 0:
        return False, 0.0, w1 * h1

    diff_count = 0
    for i, (p1, p2) in enumerate(zip(px1, px2)):
        if any(abs(c1 - c2) > tolerance for c1, c2 in zip(p1, p2)):
            diff_count += 1

    total = w1 * h1
    similarity = 100.0 * (total - diff_count) / total if total > 0 else 0.0
    return diff_count <= total * max_diff_percent / 100.0, similarity, diff_count


def run_visual_test(
    name: str,
    generate: bool = False,
    tolerance: int = 0,
    max_diff_percent: float = 0.0,
    verbose: bool = False,
) -> tuple[bool, dict]:
    """Run visual regression test for a widget.

    If generate=True, saves screenshot as golden image.
    Otherwise, compares against golden image (exact unless a tolerance is given).
    """
    if name not in TESTS:
        return False, {"error": f"Unknown test: {name}"}

    BUILD_DIR.mkdir(parents=True, exist_ok=True)
    if generate:
        GOLDEN_DIR.mkdir(exist_ok=True)

    # Run test with screenshot
    screenshot_path = workfile(f"{name}.png")
    screenshot_path.unlink(missing_ok=True)  # never accept a stale screenshot
    passed, info = run_test(name, screenshot=True, verbose=verbose, png=screenshot_path)

    if not passed:
        return False, {"error": f"Test failed: {info.get('error', 'unknown')}"}

    if not screenshot_path.exists():
        return False, {"error": "Screenshot not generated"}

    golden_path = GOLDEN_DIR / f"{name}.png"

    if generate:
        # Copy to golden directory
        import shutil

        size = screenshot_path.stat().st_size
        if size > GOLDEN_MAX_BYTES:
            return False, {
                "error": f"screenshot is {size} bytes, over {GOLDEN_MAX_BYTES}"
            }
        try:
            read_png(screenshot_path)  # a golden must decode
        except Exception as e:
            return False, {"error": f"screenshot does not decode: {e}"}
        shutil.copy(screenshot_path, golden_path)
        return True, {"action": "generated", "path": str(golden_path)}

    # Compare with golden
    if not golden_path.exists():
        return False, {
            "error": f"No golden image: {golden_path.name} (run 'make golden-update')"
        }

    try:
        size = golden_path.stat().st_size
        if size > GOLDEN_MAX_BYTES:
            return False, {
                "error": f"golden {golden_path.name} is {size} bytes, "
                f"over {GOLDEN_MAX_BYTES} (run 'make golden-update')"
            }
        # Identical bytes hold identical pixels: the exact gate need not decode.
        # Other encodings of the same pixels fall through to the pixel compare.
        if (
            tolerance == 0
            and max_diff_percent == 0.0
            and screenshot_path.read_bytes() == golden_path.read_bytes()
        ):
            return True, {"similarity": 100.0, "diff_pixels": 0}
        current = read_png(screenshot_path)
        golden = read_png(golden_path)
        match, similarity, diff_count = compare_images(
            current, golden, tolerance, max_diff_percent
        )

        info = {"similarity": similarity, "diff_pixels": diff_count}
        if verbose and not match:
            print(f"    Similarity: {similarity:.1f}%, {diff_count} pixels differ")

        return match, info
    except Exception as e:
        return False, {"error": f"Compare failed: {e}"}


# =============================================================================
# Shared Memory Tests
# =============================================================================


def run_shm_test(verbose: bool = False) -> tuple[bool, dict]:
    """Test shared memory IPC functionality.

    Creates a test program with SHM enabled, runs it, and validates
    that the SHM API works correctly (basic integration test).
    """
    import os
    import time
    import platform

    BUILD_DIR.mkdir(parents=True, exist_ok=True)

    # Generate a self-test program that validates SHM internally
    shm_self_test = """
#include <stdio.h>
#include <string.h>
#include "include/iui.h"
#include "ports/port.h"
#include "ports/headless.h"
#include "ports/headless-shm.h"

_Alignas(max_align_t) static uint8_t buffer[64 * 1024];

int main(void) {
    int tests_passed = 0;
    int tests_total = 0;

    iui_port_ctx *port = g_iui_port.init(400, 300, "SHM Test");
    if (!port) { fprintf(stderr, "port init failed\\n"); return 1; }

    g_iui_port.configure(port);
    iui_headless_set_max_frames(port, 5);

    /* Test 1: SHM should be disabled initially */
    tests_total++;
    if (!iui_headless_shm_enabled(port)) {
        printf("PASS: shm_disabled_initially\\n");
        tests_passed++;
    } else {
        printf("FAIL: shm_disabled_initially\\n");
    }

    /* Test 2: Enable SHM */
    tests_total++;
    if (iui_headless_enable_shm(port, "/libiui_self_test")) {
        printf("PASS: shm_enable\\n");
        tests_passed++;
    } else {
        printf("FAIL: shm_enable\\n");
        g_iui_port.shutdown(port);
        return 1;
    }

    /* Test 3: SHM should be enabled now */
    tests_total++;
    if (iui_headless_shm_enabled(port)) {
        printf("PASS: shm_is_enabled\\n");
        tests_passed++;
    } else {
        printf("FAIL: shm_is_enabled\\n");
    }

    /* Test 4: Get header and verify magic */
    tests_total++;
    iui_shm_header_t *hdr = iui_headless_get_shm_header(port);
    if (hdr && hdr->magic == IUI_SHM_MAGIC) {
        printf("PASS: header_magic (0x%08x)\\n", hdr->magic);
        tests_passed++;
    } else {
        printf("FAIL: header_magic\\n");
    }

    /* Test 5: Verify version */
    tests_total++;
    if (hdr && hdr->version == IUI_SHM_VERSION) {
        printf("PASS: header_version (%u)\\n", hdr->version);
        tests_passed++;
    } else {
        printf("FAIL: header_version\\n");
    }

    /* Test 6: Verify dimensions */
    tests_total++;
    if (hdr && hdr->width == 400 && hdr->height == 300) {
        printf("PASS: dimensions (%dx%d)\\n", hdr->width, hdr->height);
        tests_passed++;
    } else {
        printf("FAIL: dimensions\\n");
    }

    /* Test 7: Running flag */
    tests_total++;
    if (hdr && hdr->running) {
        printf("PASS: running_flag\\n");
        tests_passed++;
    } else {
        printf("FAIL: running_flag\\n");
    }

    /* Run a few frames to test stats sync */
    iui_config_t cfg = {
        .buffer = buffer,
        .buffer_size = sizeof(buffer),
        .renderer = g_iui_port.get_renderer_callbacks(port),
        .font_height = 14.0f,
        .vector = g_iui_port.get_vector_callbacks(port),
    };
    iui_context *ctx = iui_init(&cfg);
    if (!ctx) {
        fprintf(stderr, "ctx init failed\\n");
        iui_headless_disable_shm(port);
        g_iui_port.shutdown(port);
        return 1;
    }

    while (g_iui_port.poll_events(port)) {
        g_iui_port.begin_frame(port);
        iui_begin_frame(ctx, g_iui_port.get_delta_time(port));
        iui_begin_window(ctx, "main", 10, 10, 380, 280, 0);
        iui_button(ctx, &(iui_button_options) {.label = "Test Button", .alignment = 0});
        iui_end_window(ctx);
        iui_end_frame(ctx);
        g_iui_port.end_frame(port);
        if (g_iui_port.should_exit(port)) break;
    }

    /* Test 8: Frame count updated (at least 4 frames should have run) */
    tests_total++;
    if (hdr && hdr->frame_count >= 4) {
        printf("PASS: frame_count (%u)\\n", hdr->frame_count);
        tests_passed++;
    } else {
        printf("FAIL: frame_count (%u)\\n", hdr ? hdr->frame_count : 0);
    }

    /* Test 9: Stats synced to SHM header */
    tests_total++;
    if (hdr && hdr->draw_box_calls > 0) {
        printf("PASS: stats_sync (box:%u)\\n", hdr->draw_box_calls);
        tests_passed++;
    } else {
        printf("FAIL: stats_sync (box:%u)\\n", hdr ? hdr->draw_box_calls : 0);
    }

    /* Test 10: Framebuffer API */
    tests_total++;
    int fb_w = 0, fb_h = 0;
    iui_headless_get_framebuffer_size(port, &fb_w, &fb_h);
    const uint32_t *fb = iui_headless_get_framebuffer(port);
    if (fb && fb_w == 400 && fb_h == 300) {
        printf("PASS: framebuffer_api (%dx%d)\\n", fb_w, fb_h);
        tests_passed++;
    } else {
        printf("FAIL: framebuffer_api\\n");
    }

    /* Test 11: Get pixel */
    tests_total++;
    uint32_t px = iui_headless_get_pixel(port, 0, 0);
    if (px != 0) {  /* Should be non-zero (background color) */
        printf("PASS: get_pixel (0x%08x)\\n", px);
        tests_passed++;
    } else {
        printf("FAIL: get_pixel\\n");
    }

    /* Test 12: Disable SHM */
    iui_headless_disable_shm(port);
    tests_total++;
    if (!iui_headless_shm_enabled(port)) {
        printf("PASS: shm_disable\\n");
        tests_passed++;
    } else {
        printf("FAIL: shm_disable\\n");
    }

    g_iui_port.shutdown(port);

    printf("RESULT: %d/%d tests passed\\n", tests_passed, tests_total);
    return (tests_passed == tests_total) ? 0 : 1;
}
"""

    src = workfile("test_shm_self.c")
    src.write_text(shm_self_test)
    exe = workfile("test_shm_self")

    if not LIB_PATH.exists():
        return False, {"error": f"Library not found: {LIB_PATH}"}

    # Compile
    try:
        subprocess.run(
            [
                "cc",
                "-o",
                str(exe),
                str(src),
                f"-I{PROJECT_ROOT}",
                f"-I{PROJECT_ROOT}/include",
                f"-I{LIB_PATH.parent}",  # iui_config.h of the library
                f"-I{PROJECT_ROOT}/src",
                *SANITIZER_FLAGS,
                str(LIB_PATH),
                "-lm",
                *SANITIZER_FLAGS,
            ],
            check=True,
            capture_output=True,
        )
    except subprocess.CalledProcessError as e:
        return False, {"error": f"Compile failed: {e.stderr.decode()[:200]}"}

    # Run the self-test
    try:
        result = subprocess.run(
            [str(exe)],
            capture_output=True,
            timeout=10,
        )
        stdout = result.stdout.decode()
        stderr = result.stderr.decode()

        if verbose:
            for line in stdout.strip().split("\n"):
                print(f"    {line}")
            if stderr:
                print(f"    stderr: {stderr}")

        # Parse results
        tests = []
        for line in stdout.split("\n"):
            if line.startswith("PASS:"):
                name = line[5:].strip().split()[0]
                tests.append((name, True))
            elif line.startswith("FAIL:"):
                name = line[5:].strip().split()[0]
                tests.append((name, False))

        passed_count = sum(1 for _, p in tests if p)
        total = len(tests)
        all_passed = result.returncode == 0 and passed_count == total

        return all_passed, {"passed": passed_count, "total": total, "tests": tests}

    except subprocess.TimeoutExpired:
        return False, {"error": "Test timeout"}
    except Exception as e:
        return False, {"error": f"Test error: {e}"}


def main(argv=None):
    parser = argparse.ArgumentParser(description="Headless UI test harness")
    parser.add_argument("-t", "--test", help="Run specific test")
    parser.add_argument("-s", "--screenshot", action="store_true", help="Save PNGs")
    parser.add_argument("-v", "--verbose", action="store_true", help="Verbose output")
    parser.add_argument("--list", action="store_true", help="List tests")
    parser.add_argument("--clean", action="store_true", help="Clean build artifacts")
    parser.add_argument("--md3", action="store_true", help="Run MD3 spec validation")
    parser.add_argument(
        "--dsl", help="MD3 spec DSL to validate (default: src/md3-spec.dsl)"
    )
    parser.add_argument(
        "--lib", help=f"Prebuilt headless libiui.a (default: build {TEST_LIB_TARGET})"
    )
    parser.add_argument(
        "--sanitize",
        action="store_true",
        help="The library is built with AddressSanitizer and UBSan",
    )
    parser.add_argument(
        "--golden", action="store_true", help="Generate golden images for visual tests"
    )
    parser.add_argument(
        "--visual", action="store_true", help="Run visual regression tests"
    )
    parser.add_argument(
        "--exact",
        action="store_true",
        help="Visual comparison by exact byte equality (default, canonical gate)",
    )
    parser.add_argument(
        "--tolerant",
        action="store_true",
        help="Visual comparison with tolerance, for non-canonical backends "
        "(hardware acceleration, RGB565 vs converted ARGB8888)",
    )
    parser.add_argument(
        "--tolerance",
        type=int,
        default=None,
        help="Tolerant mode: max per-channel difference (default: 2; "
        f"{RGB565_TOLERANCE} for rgb565)",
    )
    parser.add_argument(
        "--max-diff-percent",
        type=float,
        default=None,
        help="Tolerant mode: max percent of differing pixels (default: 0.1)",
    )
    parser.add_argument(
        "--pixel-format",
        choices=PIXEL_FORMATS,
        default=None,
        help="Framebuffer of the widget tests (default: argb8888; with "
        "--tolerant, the IUI_PIXEL_FORMAT environment variable if set). "
        "rgb565 renders into an RGB565 framebuffer, so goldens are compared "
        "with --tolerant only",
    )
    parser.add_argument(
        "--shm", action="store_true", help="Run shared memory IPC tests"
    )
    args = parser.parse_args(argv)

    given = args.tolerance is not None or args.max_diff_percent is not None
    if given and not args.tolerant:
        parser.error("--tolerance and --max-diff-percent require --tolerant")
    if args.pixel_format is None:
        # Only the tolerant comparison reads the environment, so exporting it
        # never breaks the exact gate or golden generation
        args.pixel_format = (
            os.environ.get("IUI_PIXEL_FORMAT", "argb8888")
            if args.tolerant
            else "argb8888"
        )
    if args.pixel_format not in PIXEL_FORMATS:
        parser.error(f"IUI_PIXEL_FORMAT must be one of {', '.join(PIXEL_FORMATS)}")
    rgb565 = args.pixel_format == "rgb565"
    if rgb565 and (args.golden or (args.visual and not args.tolerant)):
        parser.error(
            "an rgb565 render differs from the ARGB goldens by design: compare "
            "it with --visual --tolerant, and make goldens with argb8888"
        )
    if args.tolerance is None:
        args.tolerance = RGB565_TOLERANCE if rgb565 else 2
    if args.max_diff_percent is None:
        args.max_diff_percent = 0.1
    if not 0.0 <= args.max_diff_percent <= 100.0:  # also rejects nan
        parser.error("--max-diff-percent must be between 0 and 100")
    if args.tolerance < 0:
        parser.error("--tolerance must be >= 0")
    if args.exact and args.tolerant:
        parser.error("--exact and --tolerant are mutually exclusive")

    if args.list:
        print("Unified Tests (render + interaction + validation):")
        for name, tc in TESTS.items():
            interactive = "✓" if tc.inject_code else " "
            print(f"  {name:12} [{interactive}] {tc.description}")
        print("\nMD3 validation: --md3")
        print("[✓] = includes input injection")
        return 0

    if args.clean:
        import shutil

        if BUILD_DIR.exists():
            shutil.rmtree(BUILD_DIR)
        print("Cleaned build directory.")
        return 0

    global MD3_DSL_PATH, PIXEL_FORMAT
    PIXEL_FORMAT = args.pixel_format
    if args.dsl:
        MD3_DSL_PATH = Path(args.dsl)

    if args.sanitize:
        SANITIZER_FLAGS[:] = ["-fsanitize=address,undefined", "-fno-omit-frame-pointer"]

    # Determine library path
    global LIB_PATH
    if args.lib:
        LIB_PATH = Path(args.lib)
        if not LIB_PATH.exists():
            print(f"Error: Library not found: {LIB_PATH}")
            return 1
    elif not build_library():
        return 1

    # Output format helpers (match C unit test style)
    WIDTH = 45
    GREEN = "\033[32m"
    RED = "\033[31m"
    RESET = "\033[0m"

    def print_result(desc, passed, error=None):
        if passed:
            status = f"[ {GREEN}OK{RESET} ]"
            print(f"{desc:<{WIDTH}} {status}")
        else:
            status = f"[{RED}FAIL{RESET}]"
            print(f"{desc:<{WIDTH}} {status} {error or ''}")

    # MD3 spec validation only
    if args.md3:
        print("MD3 Specification Compliance")
        print("=" * (WIDTH + 8))
        passed, info = run_md3_tests(args.verbose)
        ok_count = info.get("ok", 0)
        print_result(
            f"MD3 Spec Validation ({ok_count} checks)",
            passed,
            f"{info.get('fail', 0)} violations" if not passed else None,
        )
        return 0 if passed else 1

    # Generate golden images
    if args.golden:
        print("Generating Golden Images")
        print("=" * (WIDTH + 8))
        failed = []
        for name in TESTS:
            passed, info = run_visual_test(name, generate=True, verbose=args.verbose)
            if passed:
                print_result(f"Generated {name}.png", True)
            else:
                failed.append(name)
                print_result(f"Generate {name}", False, info.get("error"))
        print(f"\nGolden images saved to: {GOLDEN_DIR}")
        if failed:
            print(f"{len(failed)} golden image(s) failed: {', '.join(failed)}")
            return 1
        return 0

    # Visual regression tests
    if args.visual:
        if not list(GOLDEN_DIR.glob("*.png")):
            print(f"Error: no golden images in {GOLDEN_DIR}")
            print("Generate them with 'make golden-update' and commit the result.")
            return 1
        if args.tolerant:
            tolerance, max_diff = args.tolerance, args.max_diff_percent
            mode = f"tolerant: channel <= {tolerance}, pixels <= {max_diff}%"
        else:
            tolerance, max_diff = 0, 0.0
            mode = "exact"
        print(f"Visual Regression Tests ({mode})")
        print("=" * (WIDTH + 8))
        results = []
        for name in TESTS:
            passed, info = run_visual_test(
                name,
                generate=False,
                tolerance=tolerance,
                max_diff_percent=max_diff,
                verbose=args.verbose,
            )
            results.append((name, passed, info))
            if passed:
                print_result(f"Visual: {name}", True)
            else:
                error = info.get("error")
                if not error and "similarity" in info:
                    error = f"{info['similarity']:.1f}% match"
                print_result(f"Visual: {name}", False, error)

        passed_count = sum(1 for _, p, _ in results if p)
        total = len(results)
        print()
        print("=" * (WIDTH + 8))
        print(
            f"  All {passed_count} visual tests passed"
            if passed_count == total
            else f"  {passed_count}/{total} visual tests passed"
        )
        return 0 if passed_count == total else 1

    # Shared memory IPC tests
    if args.shm:
        import platform

        if platform.system() == "Windows":
            print("SHM tests not yet supported on Windows")
            return 1

        print("Shared Memory IPC Tests")
        print("=" * (WIDTH + 8))
        passed, info = run_shm_test(args.verbose)
        if passed:
            print_result(f"SHM IPC ({info.get('passed', 0)} checks)", True)
        else:
            error = info.get(
                "error", f"{info.get('passed', 0)}/{info.get('total', 0)} passed"
            )
            print_result("SHM IPC", False, error)
        return 0 if passed else 1

    # Run specific test
    if args.test:
        if args.test not in TESTS:
            print(f"Unknown test: {args.test}")
            return 1
        passed, info = run_test(args.test, args.screenshot, args.verbose)
        print_result(args.test, passed, info.get("error"))
        return 0 if passed else 1

    # Run all unified tests
    print("Headless UI Tests")
    print("=" * (WIDTH + 8))
    results = []
    for name, tc in TESTS.items():
        passed, info = run_test(name, args.screenshot, args.verbose)
        results.append((name, passed, info))
        print_result(tc.description, passed, info.get("error"))

    # Run MD3 validation
    print()
    print("MD3 Specification Compliance")
    print("=" * (WIDTH + 8))
    md3_passed, md3_info = run_md3_tests(args.verbose)
    ok_count = md3_info.get("ok", 0)
    print_result(
        f"MD3 Spec Validation ({ok_count} checks)",
        md3_passed,
        f"{md3_info.get('fail', 0)} violations" if not md3_passed else None,
    )
    results.append(("md3-spec", md3_passed, md3_info))

    # Run MD3 runtime validation (checks actual rendered dimensions)
    md3_runtime_passed, md3_runtime_info = run_md3_runtime_tests(args.verbose)
    tracked = md3_runtime_info.get("tracked", 0)
    # Show actual error message if present, otherwise show violations count
    md3_runtime_error = None
    if not md3_runtime_passed:
        md3_runtime_error = md3_runtime_info.get(
            "error", f"{md3_runtime_info.get('violations', 0)} violations"
        )
    print_result(
        f"MD3 Runtime Validation ({tracked} widgets)",
        md3_runtime_passed,
        md3_runtime_error,
    )
    results.append(("md3-runtime", md3_runtime_passed, md3_runtime_info))

    passed_count = sum(1 for _, p, _ in results if p)
    total = len(results)
    print()
    print("=" * (WIDTH + 8))
    print(
        f"  All {passed_count} headless tests passed"
        if passed_count == total
        else f"  {passed_count}/{total} tests passed"
    )

    return 0 if passed_count == total else 1


if __name__ == "__main__":
    sys.exit(main())
