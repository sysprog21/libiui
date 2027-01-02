/*
 * Vector text bounds at another font scale
 *
 * Built by make check-unit with IUI_FONT_UNITS_PER_EM overridden, against
 * src/font.c alone: the recorded extent of a vector text must still contain
 * every glyph point.
 */

#include <stdio.h>

#include "vtext-bound.h"

/* font.c reports a glyph drop to the context; this build has none */
void iui_status_report(iui_context *ctx,
                       iui_status status,
                       iui_status_detail_t detail)
{
    (void) ctx, (void) status, (void) detail;
}

int main(void)
{
    if (!vtext_bound_holds()) {
        fprintf(stderr, "vtext-scale: a glyph reaches past its extent\n");
        return 1;
    }
    printf("vtext-scale: extents hold at %g units per em\n",
           (double) IUI_FONT_UNITS_PER_EM);
    return 0;
}
