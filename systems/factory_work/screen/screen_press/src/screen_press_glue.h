#ifndef SYSTEMS_FACTORY_WORK_SCREEN_SCREEN_PRESS_SRC_SCREEN_PRESS_GLUE_H
#define SYSTEMS_FACTORY_WORK_SCREEN_SCREEN_PRESS_SRC_SCREEN_PRESS_GLUE_H

#include <stdbool.h>

#include "lib/mod/ui/catalog/ui_catalog.h"
#include "lib/rt/evcontract/evcontract.h"
#include "systems/factory_work/screen/catalog/screen_catalog.h"
#include "systems/factory_work/screen/screen_press/screen_press.h"

void screen_press_on_ui_action(const ev_view *view, const ev_head *head, const ui_action *event, ev_out *out);

void screen_press_count_on_opened(void *state, const ev_head *head, const ui_opened *event);
void screen_press_count_on_viewer(void *state, const ev_head *head, const ui_viewer *event);
void screen_press_count_on_closed(void *state, const ev_head *head, const ui_closed *event);
void screen_press_count_on_pressed(void *state, const ev_head *head, const screen_pressed *event);

__attribute__((warn_unused_result)) bool screen_press_emit_pressed(ev_out *out, const screen_pressed *event);

#endif
