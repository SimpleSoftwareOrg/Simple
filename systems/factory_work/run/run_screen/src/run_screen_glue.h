#ifndef SYSTEMS_FACTORY_WORK_RUN_RUN_SCREEN_SRC_RUN_SCREEN_GLUE_H
#define SYSTEMS_FACTORY_WORK_RUN_RUN_SCREEN_SRC_RUN_SCREEN_GLUE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/proc/catalog/proc_catalog.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/factory_work/run/run_screen/run_screen.h"

__attribute__((warn_unused_result)) const run_view *run_screen_read_view(const ev_view *view);
__attribute__((warn_unused_result)) const run_output_index *run_screen_read_outputs(const ev_view *view);
__attribute__((warn_unused_result)) const run_ledger_book *run_screen_read_ledger(const ev_view *view);
__attribute__((warn_unused_result)) const run_issues_book *run_screen_read_issues(const ev_view *view);
__attribute__((warn_unused_result)) bool run_screen_emit_ask(ev_out *out, const run_output_wanted *event);
__attribute__((warn_unused_result)) bool run_screen_emit_read(ev_out *out, const run_show_read *event);
__attribute__((warn_unused_result)) bool run_screen_emit_said(ev_out *out, const run_said_read *event);
__attribute__((warn_unused_result)) unsigned char *run_screen_emit_part(ev_out *out, const run_show_part *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) bool run_screen_ask_last(const ev_view *view, uint64_t run_id, ev_out *out);
__attribute__((warn_unused_result)) clockwake_need run_screen_need_view(const ev_view *view, int64_t time_us);

void run_screen_on_answered(const ev_view *view, const ev_head *head, const run_answered *event, ev_out *out);
void run_screen_on_listed(const ev_view *view, const ev_head *head, const run_issues_listed *event, ev_out *out);
void run_screen_on_stored(const ev_view *view, const ev_head *head, const proc_output_stored *event, ev_out *out);
void run_screen_on_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out);
void run_screen_on_boot(const ev_view *view, const ev_head *head, const ev_started *event, ev_out *out);
void run_screen_on_show_asked(const ev_view *view, const ev_head *head, const run_show_asked *event, ev_out *out);
void run_screen_on_show_read(const ev_view *view, const ev_head *head, const run_show_read *event, ev_out *out);
void run_screen_on_said_read(const ev_view *view, const ev_head *head, const run_said_read *event, ev_out *out);

void run_screen_view_on_answered(run_view *screen, const ev_head *head, const run_answered *event);
void run_screen_view_on_asked(run_view *screen, const ev_head *head, const run_asked *event);
void run_screen_view_on_again_asked(run_view *screen, const ev_head *head, const run_again_asked *event);
void run_screen_view_on_guarded(run_view *screen, const ev_head *head, const run_patch_guarded *event, ev_bytes tail);
void run_screen_view_on_patch_ready(run_view *screen, const ev_head *head, const run_patch_ready *event, ev_bytes tail);
void run_screen_view_on_window(run_view *screen, const ev_head *head, const run_output_window *event, ev_bytes tail);
void run_screen_blank_note_page(run_screen_patch *patch, uint64_t key);
void run_screen_view_on_brief_failed(run_view *screen, const ev_head *head, const run_brief_failed *event);
void run_screen_view_on_follows(run_view *screen, const ev_head *head, const run_follows *event, ev_bytes tail);
void run_screen_view_on_show_asked(run_view *screen, const ev_head *head, const run_show_asked *event);
void run_screen_view_on_show_part(run_view *screen, const ev_head *head, const run_show_part *event, ev_bytes tail);
void run_screen_view_on_tick(run_view *screen, const ev_head *head, const clock_tick *event);
void run_screen_view_on_wake(run_view *screen, const ev_head *head, const clock_wake *event);
void run_screen_view_on_boot(run_view *screen, const ev_head *head, const ev_started *event);

#endif
