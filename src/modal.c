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

static int modal_find_slot(const iui_context *ctx,
                           uint32_t id,
                           const void *owner)
{
    for (int i = ctx->modal.depth - 1; i >= 0; i--) {
        const iui_modal_entry *e = &ctx->modal.stack[i];
        if (e->owner == owner && e->id == id)
            return i;
    }
    return -1;
}

bool iui_overlay_modal_begin(iui_context *ctx,
                             const char *id,
                             const void *owner)
{
    if (!id)
        return false;

    iui_modal_state *m = &ctx->modal;
    uint32_t modal_id = iui_hash_str(id);
    int slot = modal_find_slot(ctx, modal_id, owner);

    if (slot < 0) {
        if (m->depth >= IUI_MODAL_STACK_DEPTH)
            return false;
        slot = m->depth++;
        m->stack[slot] = (iui_modal_entry) {
            .owner = owner,
            .id = modal_id,
            .parent = m->rendering,
            /* The press that opened this modal is still down; its release must
             * not count as a click outside (see iui_modal_should_close).
             */
            .ignore_release = (ctx->mouse_held & IUI_MOUSE_LEFT) != 0,
        };
    }

    /* Re-entering an open owner renews it without evicting nested owners above
     * it; they keep input until they are released.
     */
    iui_modal_entry *e = &m->stack[slot];
    e->renewed_frame = m->frame;
    /* Beginning again while already drawing keeps the saved outer owner */
    if (m->rendering != slot + 1)
        e->prev_rendering = m->rendering;
    m->rendering = slot + 1;
    return true;
}

void iui_overlay_modal_end(iui_context *ctx, const void *owner)
{
    iui_modal_state *m = &ctx->modal;
    if (m->rendering > 0 && m->stack[m->rendering - 1].owner == owner)
        m->rendering = m->stack[m->rendering - 1].prev_rendering;
}

void iui_overlay_modal_release(iui_context *ctx, const void *owner)
{
    modal_release_slot(ctx, iui_overlay_modal_find(ctx, owner));
}

bool iui_begin_modal(iui_context *ctx, const char *id)
{
    return ctx && iui_overlay_modal_begin(ctx, id, NULL);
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

/* Topmost user modal (NULL owner), or -1 */
static int modal_top_user_slot(const iui_context *ctx)
{
    return iui_overlay_modal_find(ctx, NULL);
}

void iui_close_modal(iui_context *ctx)
{
    if (!ctx)
        return;

    /* Close the user modal being drawn, else the topmost one. */
    const iui_modal_state *m = &ctx->modal;
    int slot = modal_top_user_slot(ctx);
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

    const iui_modal_state *m = &ctx->modal;
    int slot = modal_top_user_slot(ctx);
    /* A nested overlay above it owns the click */
    if (slot < 0 || slot != m->depth - 1)
        return false;

    const iui_modal_entry *e = &m->stack[slot];

    /* Ignore the opening frame and the release of the press that opened the
     * modal (a button acting on press opens it one frame before release).
     */
    if (e->frames_since_open < 1 || e->ignore_release)
        return false;

    return m->rendering != slot + 1 && !e->clicked_inside &&
           !e->released_inside && (ctx->mouse_released & IUI_MOUSE_LEFT);
}

void iui_modal_frame_begin(iui_context *ctx)
{
    iui_modal_state *m = &ctx->modal;
    m->frame++;
    m->rendering = 0;

    bool new_press = (ctx->mouse_pressed & IUI_MOUSE_LEFT) != 0;
    /* Keep the press location through the frame containing its release. */
    bool click_over =
        !((ctx->mouse_held | ctx->mouse_released) & IUI_MOUSE_LEFT);
    for (int i = 0; i < m->depth; i++) {
        iui_modal_entry *e = &m->stack[i];
        if (e->frames_since_open == 0)
            e->frames_since_open = 1;
        if (new_press || click_over)
            e->clicked_inside = false;
        e->released_inside = false;

        /* A new press means the opening press is over, even if its release was
         * consumed or lost.
         */
        if (new_press)
            e->ignore_release = false;
    }
}

void iui_modal_frame_end(iui_context *ctx)
{
    iui_modal_state *m = &ctx->modal;

    if (ctx->mouse_released & IUI_MOUSE_LEFT) {
        for (int i = 0; i < m->depth; i++)
            m->stack[i].ignore_release = false;
    }

    /* Release owners whose widget was not drawn this frame (view switched,
     * guarded begin call skipped after *_close(), dropdown removed, ...).
     * Releasing an orphan also drops the overlays nested in it.
     */
    for (int i = 0; i < m->depth;) {
        if (m->stack[i].renewed_frame != m->frame)
            modal_release_slot(ctx, i);
        else
            i++;
    }
    m->rendering = 0;
}
