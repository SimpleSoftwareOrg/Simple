#ifndef SYSTEMS_FACTORY_WORK_SCREEN_SCREEN_RUN_SRC_SCREEN_RUN_GLUE_H
#define SYSTEMS_FACTORY_WORK_SCREEN_SCREEN_RUN_SRC_SCREEN_RUN_GLUE_H

#include <stdbool.h>

#include "lib/mod/ui/catalog/ui_catalog.h"
#include "lib/rt/evcontract/evcontract.h"
#include "systems/factory_work/screen/catalog/screen_catalog.h"
#include "systems/factory_work/screen/screen_run/screen_run.h"

void screen_run_on_action(const ev_view *view, const ev_head *head, const ui_action *event, ev_out *out);
__attribute__((warn_unused_result)) bool screen_run_emit_asked(ev_out *out, const run_asked *event);
__attribute__((warn_unused_result)) bool screen_run_emit_start(ev_out *out, const run_start_asked *event);
__attribute__((warn_unused_result)) unsigned char *screen_run_emit_again(ev_out *out, const run_again_asked *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) bool screen_run_emit_show(ev_out *out, const run_show_asked *event);

#endif
