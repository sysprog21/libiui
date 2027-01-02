/* Stand-ins for a host's renderer callbacks, shared by the examples */

static void host_draw_box(iui_rect_t rect, float radius, uint32_t color, void *user)
{
    (void) rect, (void) radius, (void) color, (void) user;
}

static void host_draw_text(float x, float y, const char *text, uint32_t color, void *user)
{
    (void) x, (void) y, (void) text, (void) color, (void) user;
}

static void host_set_clip(uint16_t min_x, uint16_t min_y, uint16_t max_x, uint16_t max_y, void *user)
{
    (void) min_x, (void) min_y, (void) max_x, (void) max_y, (void) user;
}

static float host_text_width(const char *text, void *user)
{
    (void) user;
    return 8.f * (float) strlen(text);
}
