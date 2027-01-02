#include "internal.h"

/* Modal owner stack
 *
 * Every modal overlay (user modals from IUI_OVERLAY_MODAL and built-in overlays
 * such as menus, dialogs, pickers and modal sheets) is an owner on a small
 * stack. An overlay opened while another is open, typically from inside its
 * content (a dropdown inside a full-screen dialog), is pushed above it, and
 * only the top owner's content receives input. Owners re-enter the stack every
 * frame they are drawn; an owner that is not drawn for a whole frame is
 * released at the end of that frame, so an overlay whose widget simply stops
 * being called can never block input forever.
 */

/* Follow @slot (1-based) back through the owners that were drawing when it
 * began, skipping removed ones, and return its new 1-based slot. Re-entering an
 * open owner from the content of one nested in it links their saved slots into
 * a loop, so the walk stops after visiting every owner once, at no owner.
 */
static int modal_remap(const iui_modal_state *m,
                       const bool *gone,
                       const int *map,
                       int slot)
{
    for (int steps = 0; slot > 0 && gone[slot - 1]; steps++)
        slot = steps < m->depth ? m->stack[slot - 1].prev_rendering : 0;
    return slot > 0 ? map[slot - 1] + 1 : 0;
}

/* Move a surface's recorded 1-based @slot with its owner; a surface of a
 * removed owner gets -1, which matches no owner.
 */
static void modal_remap_surface(const iui_modal_state *m,
                                const bool *gone,
                                const int *map,
                                int *slot)
{
    if (*slot > 0 && *slot <= m->depth)
        *slot = gone[*slot - 1] ? -1 : map[*slot - 1] + 1;
}

/* Close the owner in @slot together with the overlays nested in it. Unrelated
 * owners above it (top-level siblings opened later) stay open.
 */
static void modal_release_slot(iui_context *ctx, int slot)
{
    iui_modal_state *m = &ctx->modal;
    if (slot < 0 || slot >= m->depth)
        return;

    /* Children always sit above their parent, so one upward pass finds every
     * descendant of @slot.
     */
    bool gone[IUI_MODAL_STACK_DEPTH] = {false};
    int map[IUI_MODAL_STACK_DEPTH];
    gone[slot] = true;
    for (int i = slot + 1; i < m->depth; i++) {
        int parent = m->stack[i].parent;
        gone[i] = parent > 0 && gone[parent - 1];
    }
    int kept = 0;
    for (int i = 0; i < m->depth; i++)
        map[i] = gone[i] ? -1 : kept++;

    /* Blocking regions and layers record the 1-based slot drawing them: keep
     * them with their owner as slots move down, and let those of removed owners
     * match no owner (-1), so a later owner reusing a slot is not blocked by
     * surfaces that were drawn in another one.
     */
    iui_layer_state_t *in = &ctx->input_layer;
    for (int b = 0; b < 2; b++) {
        for (int r = 0; r < in->region_count[b]; r++)
            modal_remap_surface(m, gone, map, &in->regions[b][r].modal);
    }
    for (int l = 0; l < in->layer_depth; l++)
        modal_remap_surface(m, gone, map, &in->layer_stack[l].modal);

    /* If a removed owner is drawing, hand the content back to whatever was
     * drawing before it began.
     */
    int rendering = modal_remap(m, gone, map, m->rendering);
    for (int i = 0; i < m->depth; i++) {
        if (gone[i])
            continue;
        iui_modal_entry e = m->stack[i];
        e.parent = modal_remap(m, gone, map, e.parent);
        e.prev_rendering = modal_remap(m, gone, map, e.prev_rendering);
        m->stack[map[i]] = e;
    }
    m->depth = kept;
    m->rendering = rendering;
}

/* Renew the owner @owner (user modal @id) for this frame, first pushing it
 * above any open owner if it is not open and @push is set.
 *
 * Returns its slot, or -1 if it is not open and was not pushed (or the stack is
 * full).
 */
static int modal_renew(iui_context *ctx,
                       const void *owner,
                       uint32_t id,
                       bool push)
{
    iui_modal_state *m = &ctx->modal;
    int slot = m->depth - 1;
    while (slot >= 0 &&
           (m->stack[slot].owner != owner || m->stack[slot].id != id))
        slot--;

    if (slot < 0) {
        if (!push)
            return -1;
        if (m->depth >= IUI_MODAL_STACK_DEPTH) {
            iui_status_report(ctx, IUI_ERR_CAPACITY, IUI_DETAIL_MODAL_DEPTH);
            return -1;
        }
        slot = m->depth++;
        m->stack[slot] = (iui_modal_entry) {
            .owner = owner,
            .id = id,
            .open_frame = ctx->input_frame,
            .parent = m->rendering,
        };
    }
    m->stack[slot].renewed = true;
    /* Every frame an open owner is renewed, so a reset of the marks sees it */
    iui_mark(&ctx->marks.modal_depth, m->depth);
    return slot;
}

/* Start drawing the content of the owner in @slot (no-op for -1). Re-entering
 * an open owner does not evict nested owners above it; they keep input until
 * they are released.
 */
static bool modal_draw(iui_context *ctx, int slot)
{
    iui_modal_state *m = &ctx->modal;
    if (slot < 0)
        return false;
    /* Beginning again while already drawing keeps the saved outer owner */
    if (m->rendering != slot + 1)
        m->stack[slot].prev_rendering = m->rendering;
    m->rendering = slot + 1;
    return true;
}

bool iui_overlay_modal_begin(iui_context *ctx, const void *owner)
{
    return modal_draw(ctx, modal_renew(ctx, owner, 0, true));
}

bool iui_overlay_modal_resume(iui_context *ctx, const void *owner)
{
    return modal_draw(ctx, modal_renew(ctx, owner, 0, false));
}

bool iui_overlay_modal_enter(iui_context *ctx, const void *owner, bool open)
{
    if (!open) {
        iui_overlay_modal_release(ctx, owner);
        return false;
    }
    return iui_overlay_modal_begin(ctx, owner);
}

void iui_overlay_modal_end(iui_context *ctx, const void *owner, bool open)
{
    iui_modal_state *m = &ctx->modal;
    if (!open)
        iui_overlay_modal_release(ctx, owner);
    else if (m->rendering > 0 && m->stack[m->rendering - 1].owner == owner)
        m->rendering = m->stack[m->rendering - 1].prev_rendering;
}

void iui_overlay_modal_release(iui_context *ctx, const void *owner)
{
    modal_release_slot(ctx, iui_overlay_modal_find(ctx, owner));
}

bool iui_overlay_pressed_outside(iui_context *ctx,
                                 const void *owner,
                                 iui_rect_t rect,
                                 iui_rect_t also)
{
    /* Tested where the press landed, not where the pointer moved on to, and
     * against the part of @rect the clip shows
     */
    iui_vec2 press = ctx->left_press_pos;
    iui_rect_t visible = iui_clip_visible(ctx, rect);
    if (!(ctx->mouse_pressed & IUI_MOUSE_LEFT) || in_rect(&visible, press) ||
        in_rect(&also, press))
        return false;

    const iui_modal_state *m = &ctx->modal;
    int slot = iui_overlay_modal_find(ctx, owner);
    if (slot < 0 || slot != m->depth - 1 ||
        m->stack[slot].open_frame == ctx->left_press_frame)
        return false;

    iui_consume_left_click(ctx);
    return true;
}

bool ov_modal_begin(iui_context *ctx, const char *id)
{
    return ctx && id &&
           modal_draw(ctx, modal_renew(ctx, NULL, iui_hash_str(id), true));
}

void ov_modal_end(iui_context *ctx)
{
    if (!ctx)
        return;
    iui_modal_state *m = &ctx->modal;
    if (m->rendering > 0)
        m->rendering = m->stack[m->rendering - 1].prev_rendering;

    /* The owner stays open until closed, so clicks outside it can still be
     * detected with ov_modal_dismissed().
     */
}

void ov_modal_close(iui_context *ctx)
{
    if (!ctx)
        return;

    /* Close the user modal being drawn, else the topmost one. */
    const iui_modal_state *m = &ctx->modal;
    int slot = iui_overlay_modal_find(ctx, NULL);
    if (m->rendering > 0 && !m->stack[m->rendering - 1].owner)
        slot = m->rendering - 1;
    modal_release_slot(ctx, slot);
}

bool ov_modal_active(const iui_context *ctx)
{
    return ctx && ctx->modal.depth > 0;
}

/* True on the release of a left click that both started and ended outside the
 * topmost user modal. Built-in overlays handle their own dismissal.
 */
bool ov_modal_dismissed(const iui_context *ctx)
{
    if (!ctx)
        return false;

    /* Topmost user modal (NULL owner); a nested overlay above it owns the
     * click.
     */
    const iui_modal_state *m = &ctx->modal;
    int slot = iui_overlay_modal_find(ctx, NULL);
    if (slot < 0 || slot != m->depth - 1)
        return false;

    /* Ignore the release of the press that opened the modal (a button acting on
     * press opens it one frame before release), or of any earlier press.
     */
    const iui_modal_entry *e = &m->stack[slot];
    if ((int32_t) (ctx->left_release_frame - e->open_frame) <= 0)
        return false;

    return m->rendering != slot + 1 && !e->pressed_inside &&
           !e->released_inside && (ctx->mouse_released & IUI_MOUSE_LEFT);
}

void iui_modal_frame_begin(iui_context *ctx)
{
    iui_modal_state *m = &ctx->modal;
    m->rendering = 0;

    /* Content drawn this frame decides where the click released in it was
     * pressed and released.
     */
    for (int i = 0; i < m->depth; i++) {
        iui_modal_entry *e = &m->stack[i];
        e->renewed = false;
        e->pressed_inside = false;
        e->released_inside = false;
    }
}

void iui_modal_frame_end(iui_context *ctx)
{
    iui_modal_state *m = &ctx->modal;

    /* Release owners whose widget was not drawn this frame (view switched,
     * guarded begin call skipped after *_close(), dropdown removed, ...).
     * Releasing an orphan also drops the overlays nested in it.
     */
    for (int i = 0; i < m->depth;) {
        if (!m->stack[i].renewed)
            modal_release_slot(ctx, i);
        else
            i++;
    }
    m->rendering = 0;
}

/* Overlay dispatch
 *
 * One lifecycle for every overlay kind (see iui_overlay_kind_t). Each case
 * forwards to the kind's own functions, which live next to the widget; the
 * CONFIG_MODULE_* guards keep a disabled module's kinds from being linked.
 */

/* Options that name an overlay: a state structure, except for a user modal */
static bool overlay_valid(const iui_overlay_opts_t *o)
{
    return o && (o->kind == IUI_OVERLAY_MODAL || o->state);
}

void iui_overlay_open(iui_context *ctx, const iui_overlay_opts_t *o)
{
    (void) ctx;
    if (!overlay_valid(o))
        return;
    switch (o->kind) {
#ifdef CONFIG_MODULE_OVERLAY
    case IUI_OVERLAY_MENU:
        ov_menu_open(o->state, o->x, o->y);
        break;
    case IUI_OVERLAY_DIALOG:
        ov_dialog_open(o->state, o->title, o->message, o->buttons);
        break;
    case IUI_OVERLAY_FULLSCREEN_DIALOG:
        ov_fullscreen_open(o->state, o->title);
        break;
#endif
#ifdef CONFIG_MODULE_CONTAINER
    case IUI_OVERLAY_SNACKBAR:
        ov_snackbar_open(o->state, o->message, o->duration, o->buttons);
        break;
    case IUI_OVERLAY_BOTTOM_SHEET:
        ov_bottom_sheet_open(o->state);
        break;
#endif
#ifdef CONFIG_MODULE_NAVIGATION
    case IUI_OVERLAY_SIDE_SHEET:
        ov_side_sheet_open(o->state);
        break;
    case IUI_OVERLAY_NAV_DRAWER:
        ov_nav_drawer_open(o->state);
        break;
#endif
#ifdef CONFIG_MODULE_SEARCH
    case IUI_OVERLAY_SEARCH_VIEW:
        ov_search_open(o->state);
        break;
#endif
#ifdef CONFIG_MODULE_PICKER
    case IUI_OVERLAY_DATE_PICKER:
        ov_date_picker_open(o->state, o->year, o->month, o->day);
        break;
    case IUI_OVERLAY_TIME_PICKER:
        ov_time_picker_open(o->state, o->hour, o->minute, o->use_24h);
        break;
#endif
    default:
        break;
    }
}

void iui_overlay_close(iui_context *ctx, const iui_overlay_opts_t *o)
{
    if (!overlay_valid(o))
        return;
    switch (o->kind) {
    case IUI_OVERLAY_MODAL:
        ov_modal_close(ctx);
        break;
#ifdef CONFIG_MODULE_OVERLAY
    case IUI_OVERLAY_MENU:
        ov_menu_close(o->state);
        break;
    case IUI_OVERLAY_DIALOG:
        ov_dialog_close(o->state);
        break;
    case IUI_OVERLAY_FULLSCREEN_DIALOG:
        ov_fullscreen_close(o->state);
        break;
#endif
#ifdef CONFIG_MODULE_CONTAINER
    case IUI_OVERLAY_SNACKBAR:
        ov_snackbar_close(o->state);
        break;
    case IUI_OVERLAY_BOTTOM_SHEET:
        ov_bottom_sheet_close(o->state);
        break;
#endif
#ifdef CONFIG_MODULE_NAVIGATION
    case IUI_OVERLAY_SIDE_SHEET:
        ov_side_sheet_close(o->state);
        break;
    case IUI_OVERLAY_NAV_DRAWER:
        ov_nav_drawer_close(o->state);
        break;
#endif
#ifdef CONFIG_MODULE_SEARCH
    case IUI_OVERLAY_SEARCH_VIEW:
        ov_search_close(o->state);
        break;
#endif
#ifdef CONFIG_MODULE_PICKER
    case IUI_OVERLAY_DATE_PICKER:
        ov_date_picker_close(o->state);
        break;
    case IUI_OVERLAY_TIME_PICKER:
        ov_time_picker_close(o->state);
        break;
#endif
    default:
        break;
    }
}

int iui_overlay_begin(iui_context *ctx, const iui_overlay_opts_t *o)
{
    int none = (o && o->kind == IUI_OVERLAY_DIALOG) ? -1 : 0;
    if (!ctx || !overlay_valid(o))
        return none;
    switch (o->kind) {
    case IUI_OVERLAY_MODAL:
        return ov_modal_begin(ctx, o->id);
#ifdef CONFIG_MODULE_OVERLAY
    case IUI_OVERLAY_MENU:
        return ov_menu_begin(ctx, o->state, o->menu);
    case IUI_OVERLAY_DIALOG:
        return ov_dialog_begin(ctx, o->state, o->screen_w, o->screen_h);
    case IUI_OVERLAY_FULLSCREEN_DIALOG:
        return ov_fullscreen_begin(ctx, o->state, o->screen_w, o->screen_h);
#endif
#ifdef CONFIG_MODULE_CONTAINER
    case IUI_OVERLAY_SNACKBAR:
        return ov_snackbar_begin(ctx, o->state, o->screen_w, o->screen_h);
    case IUI_OVERLAY_BOTTOM_SHEET:
        return ov_bottom_sheet_begin(ctx, o->state, o->screen_w, o->screen_h);
#endif
#ifdef CONFIG_MODULE_NAVIGATION
    case IUI_OVERLAY_SIDE_SHEET:
        return ov_side_sheet_begin(ctx, o->state, o->screen_w, o->screen_h);
#endif
#ifdef CONFIG_MODULE_SEARCH
    case IUI_OVERLAY_SEARCH_VIEW:
        return ov_search_begin(ctx, o->state, o->screen_w, o->screen_h,
                               o->placeholder);
#endif
#ifdef CONFIG_MODULE_PICKER
    case IUI_OVERLAY_DATE_PICKER:
        return ov_date_picker_begin(ctx, o->state, o->screen_w, o->screen_h);
    case IUI_OVERLAY_TIME_PICKER:
        return ov_time_picker_begin(ctx, o->state, o->screen_w, o->screen_h);
#endif
    default:
        return none;
    }
}

void iui_overlay_end(iui_context *ctx, const iui_overlay_opts_t *o)
{
    if (!ctx || !overlay_valid(o))
        return;
    switch (o->kind) {
    case IUI_OVERLAY_MODAL:
        ov_modal_end(ctx);
        break;
#ifdef CONFIG_MODULE_OVERLAY
    case IUI_OVERLAY_MENU:
        ov_menu_end(ctx, o->state);
        break;
    case IUI_OVERLAY_FULLSCREEN_DIALOG:
        ov_fullscreen_end(ctx, o->state);
        break;
#endif
#ifdef CONFIG_MODULE_CONTAINER
    case IUI_OVERLAY_BOTTOM_SHEET:
        ov_bottom_sheet_end(ctx, o->state);
        break;
#endif
#ifdef CONFIG_MODULE_NAVIGATION
    case IUI_OVERLAY_SIDE_SHEET:
        ov_side_sheet_end(ctx, o->state);
        break;
#endif
#ifdef CONFIG_MODULE_SEARCH
    case IUI_OVERLAY_SEARCH_VIEW:
        ov_search_end(ctx, o->state);
        break;
#endif
    default:
        break;
    }
}

bool iui_overlay_item(iui_context *ctx,
                      const iui_overlay_opts_t *o,
                      const iui_overlay_item_t *item)
{
    if (!ctx || !o || !o->state || !item)
        return false;
    switch (o->kind) {
#ifdef CONFIG_MODULE_OVERLAY
    case IUI_OVERLAY_MENU:
        return ov_menu_item(ctx, o->state, item);
    case IUI_OVERLAY_FULLSCREEN_DIALOG:
        return ov_fullscreen_item(ctx, o->state, item->text);
#endif
#ifdef CONFIG_MODULE_SEARCH
    case IUI_OVERLAY_SEARCH_VIEW:
        return ov_search_item(ctx, o->state, item->leading_icon, item->text);
#endif
    default:
        return false;
    }
}

bool iui_overlay_is_open(const iui_context *ctx, const iui_overlay_opts_t *o)
{
    if (!o)
        return false;
    if (o->kind == IUI_OVERLAY_MODAL)
        return ov_modal_active(ctx);
    if (!o->state)
        return false;

    /* Every state structure keeps its visibility in a member named open. A kind
     * whose module is disabled is never open: open and close do nothing for it,
     * so a flag set by hand would stay.
     */
    switch (o->kind) {
#ifdef CONFIG_MODULE_OVERLAY
    case IUI_OVERLAY_MENU:
        return ((const iui_menu_state *) o->state)->open;
    case IUI_OVERLAY_DIALOG:
        return ((const iui_dialog_state *) o->state)->open;
    case IUI_OVERLAY_FULLSCREEN_DIALOG:
        return ((const iui_fullscreen_dialog_state *) o->state)->open;
#endif
#ifdef CONFIG_MODULE_CONTAINER
    case IUI_OVERLAY_SNACKBAR:
        return ((const iui_snackbar_state *) o->state)->open;
    case IUI_OVERLAY_BOTTOM_SHEET:
        return ((const iui_bottom_sheet_state *) o->state)->open;
#endif
#ifdef CONFIG_MODULE_NAVIGATION
    case IUI_OVERLAY_SIDE_SHEET:
        return ((const iui_side_sheet_state *) o->state)->open;
    case IUI_OVERLAY_NAV_DRAWER:
        return ((const iui_nav_drawer_state *) o->state)->open;
#endif
#ifdef CONFIG_MODULE_SEARCH
    case IUI_OVERLAY_SEARCH_VIEW:
        return ((const iui_search_view_state *) o->state)->open;
#endif
#ifdef CONFIG_MODULE_PICKER
    case IUI_OVERLAY_DATE_PICKER:
        return ((const iui_date_picker_state *) o->state)->open;
    case IUI_OVERLAY_TIME_PICKER:
        return ((const iui_time_picker_state *) o->state)->open;
#endif
    default:
        return false;
    }
}

bool iui_overlay_dismissed(const iui_context *ctx)
{
    return ov_modal_dismissed(ctx);
}
