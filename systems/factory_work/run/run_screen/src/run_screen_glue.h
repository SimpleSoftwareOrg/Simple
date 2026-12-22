#ifndef SYSTEMS_FACTORY_WORK_RUN_RUN_SCREEN_SRC_RUN_SCREEN_GLUE_H
#define SYSTEMS_FACTORY_WORK_RUN_RUN_SCREEN_SRC_RUN_SCREEN_GLUE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/proc/catalog/proc_catalog.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/factory_work/run/run_screen/run_screen.h"

const run_view *run_screen_read_view(const ev_view *view);
const run_output_index *run_screen_read_outputs(const ev_view *view);
bool run_screen_emit_wanted(ev_out *out, const run_brief_wanted *event);
bool run_screen_emit_stop(ev_out *out, const run_container_stop *event);
bool run_screen_emit_ask(ev_out *out, const run_output_wanted *event);
clockwake_need run_screen_need_view(const ev_view *view, int64_t time_us);

void run_screen_on_pressed(const ev_view *view, const ev_head *head, const run_screen_pressed *event, ev_out *out);
void run_screen_on_stored(const ev_view *view, const ev_head *head, const proc_output_stored *event, ev_out *out);
void run_screen_on_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out);
void run_screen_on_boot(const ev_view *view, const ev_head *head, const ev_started *event, ev_out *out);

void run_screen_view_on_pressed(run_view *screen, const ev_head *head, const run_screen_pressed *event);
void run_screen_view_on_started(run_view *screen, const ev_head *head, const proc_started *event);
void run_screen_view_on_exited(run_view *screen, const ev_head *head, const proc_exited *event);
void run_screen_view_on_killed(run_view *screen, const ev_head *head, const proc_killed *event);
void run_screen_view_on_timed_out(run_view *screen, const ev_head *head, const proc_timed_out *event);
void run_screen_view_on_unknown(run_view *screen, const ev_head *head, const proc_unknown *event);
void run_screen_view_on_start_refused(run_view *screen, const ev_head *head, const proc_start_refused *event);
void run_screen_view_on_refused(run_view *screen, const ev_head *head, const run_refused *event);
void run_screen_view_on_lost(run_view *screen, const ev_head *head, const run_lost *event);
void run_screen_view_on_briefed(run_view *screen, const ev_head *head, const run_brief_ready *event);
void run_screen_view_on_brief_failed(run_view *screen, const ev_head *head, const run_brief_failed *event);
void run_screen_view_on_clone_failed(run_view *screen, const ev_head *head, const run_clone_failed *event);
void run_screen_view_on_window(run_view *screen, const ev_head *head, const run_output_window *event, ev_bytes tail);
void run_screen_view_on_tick(run_view *screen, const ev_head *head, const clock_tick *event);
void run_screen_view_on_wake(run_view *screen, const ev_head *head, const clock_wake *event);
void run_screen_view_on_boot(run_view *screen, const ev_head *head, const ev_started *event);

#endif
