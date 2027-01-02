/*
 * Test Suite Runner
 */

#include "common.h"

#include "bench-scenes.h"
#include "replay.h"

static void print_usage(const char *prog)
{
    printf("Usage: %s [OPTIONS]\n", prog);
    printf("Options:\n");
    printf("  -v        Verbose output (show each test name)\n");
    printf("  -vv       Very verbose (show draw calls)\n");
    printf("  -h        Show this help\n");
}

int main(int argc, char **argv)
{
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "-h") || !strcmp(argv[i], "--help")) {
            print_usage(argv[0]);
            return 0;
        }
        if (!strcmp(argv[i], "-v"))
            g_verbose = 1;
        else if (!strcmp(argv[i], "-vv"))
            g_verbose = 2;
    }

    printf("libiui API Test Suite\n");

    /* Create context for demonstration tests */
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    if (!ctx) {
        fprintf(stderr, "Failed to create test context\n");
        free(buffer);
        return 1;
    }

    /* Part 1: Demonstration tests */
    run_demo_tests(ctx);
    free(buffer);

    /* Part 2: Unit tests */
    run_init_tests();
    run_memory_tests();
    run_format_tests();
    run_bounds_tests();
    run_layout_tests();
#ifdef CONFIG_MODULE_BASIC
    run_widget_tests();
#endif
#ifdef CONFIG_MODULE_INPUT
    run_input_tests();
#endif
    run_animation_tests();
    run_theme_tests();
    run_style_tests();
    run_text_tests();
    run_vector_tests();
    run_blend_tests();
    run_span_tests();
#if defined(CONFIG_FEATURE_RENDER_BUFFERED) && defined(BENCH_SCENES_AVAILABLE)
    run_mock_accel_tests();
#endif
    run_cull_tests();
    run_flatten_tests();
    run_string_tests();
    run_state_machine_tests();
#ifdef CONFIG_MODULE_CONTAINER
    run_new_component_tests();
#endif
#ifdef CONFIG_MODULE_OVERLAY
    run_modal_tests();
    run_input_layer_tests();
    run_snackbar_tests();
    run_elevation_tests();
#endif
#ifdef CONFIG_MODULE_CONTAINER
    run_scroll_tests();
#endif
#ifdef CONFIG_MODULE_OVERLAY
    run_textfield_icon_tests();
    run_menu_tests();
    run_dialog_tests();
#endif
#ifdef CONFIG_MODULE_BASIC
    run_slider_tests();
#endif
#ifdef CONFIG_MODULE_SELECTION
    run_chip_tests();
#endif
#ifdef CONFIG_MODULE_CONTAINER
    run_loading_tests();
#endif
#ifdef CONFIG_MODULE_ACTION
    run_fabmenu_tests();
    run_button_group_tests();
#endif
#ifdef CONFIG_MODULE_NAVIGATION
    run_toolbar_tests();
#endif
    run_spec_tests();
#ifdef CONFIG_FEATURE_FOCUS
    run_focus_tests();
#endif
    run_behavior_tests();
#ifdef CONFIG_FEATURE_DYNAMIC_COLOR
    run_dynamic_color_tests();
#endif
#ifdef CONFIG_FEATURE_DAMAGE
    run_damage_tests();
#endif
    run_clip_tests();
    run_render_cache_tests();
    run_field_tracking_tests();
    run_overflow_tests();
#ifdef CONFIG_MODULE_NAVIGATION
    run_navigation_tests();
#endif
#ifdef CONFIG_MODULE_CONTAINER
    run_bottom_sheet_tests();
#endif
    run_box_tests();
#ifdef CONFIG_MODULE_OVERLAY
    run_overlay_click_tests();
    run_overlay_nesting_tests();
#endif
    run_core_input_tests();
    run_api_example_tests();
    run_port_tests();
#if defined(CONFIG_FEATURE_RENDER_BUFFERED) && defined(BENCH_SCENES_AVAILABLE)
    run_cmdbuf_tests();
#endif
#ifdef REPLAY_SCENE_AVAILABLE
    run_replay_tests();
#endif
#ifdef CONFIG_DEMO_EXAMPLE
    run_example_tests();
    run_panel_tests();
#endif

    /* Summary */
    if (g_tests_failed == 0) {
        printf("  All %d tests passed\n", g_tests_run);
    } else {
        printf("  Results: %d tests, %d passed, %d failed\n", g_tests_run,
               g_tests_passed, g_tests_failed);
    }

    return g_tests_failed > 0 ? 1 : 0;
}
