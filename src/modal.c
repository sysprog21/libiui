#include "internal.h"

/* Modal owner stack
 *
 * Every modal overlay (user modals from iui_begin_modal and built-in overlays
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

bool iui_begin_modal(iui_context *ctx, const char *id)
{
    return ctx && id &&
           modal_draw(ctx, modal_renew(ctx, NULL, iui_hash_str(id), true));
}

void iui_end_modal(iui_context *ctx)
{
    if (!ctx)
        return;
    iui_modal_state *m = &ctx->modal;
    if (m->rendering > 0)
        m->rendering = m->stack[m->rendering - 1].prev_rendering;

    /* The owner stays open until closed, so clicks outside it can still be
     * detected with iui_modal_should_close().
     */
}

void iui_close_modal(iui_context *ctx)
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

bool iui_is_modal_active(const iui_context *ctx)
{
    return ctx && ctx->modal.depth > 0;
}

/* True on the release of a left click that both started and ended outside the
 * topmost user modal. Built-in overlays handle their own dismissal.
 */
bool iui_modal_should_close(const iui_context *ctx)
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
