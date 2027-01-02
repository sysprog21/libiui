/*
 * examples/components.h - tabs of the UI Components window
 */

#pragma once

#include "demo.h"

void components_tab_buttons(iui_context *ui);
void components_tab_widgets(iui_context *ui);
void components_tab_elevation(iui_context *ui);
void components_tab_progress(iui_context *ui, float delta_time);
/* The screen size places the side sheet of the tab */
void components_tab_extras(iui_context *ui, float screen_w, float screen_h);
