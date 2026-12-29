#ifndef SYSTEMS_FACTORY_WORK_RUN_RUN_TOOLS_SRC_RUN_TOOLS_GLUE_H
#define SYSTEMS_FACTORY_WORK_RUN_RUN_TOOLS_SRC_RUN_TOOLS_GLUE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/mod/project/catalog/project_book.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/view/args/args.h"
#include "systems/factory_work/run/catalog/run_catalog.h"
#include "systems/factory_work/run/run_book/run_book_lists.h"
#include "systems/factory_work/run/run_disk/run_disk.h"
#include "systems/factory_work/run/run_tools/run_tools.h"

void run_tools_on_call_asked(const ev_view *view, const ev_head *head, const call_request *event, ev_out *out);
void run_tools_on_answered(const ev_view *view, const ev_head *head, const run_answered *event, ev_out *out);
void run_tools_on_show_read(const ev_view *view, const ev_head *head, const run_show_read *event, ev_out *out);
void run_tools_on_said_read(const ev_view *view, const ev_head *head, const run_said_read *event, ev_out *out);

void run_tools_waits_on_call_asked(run_tools_waits *ring, const ev_head *head, const call_request *event);
void run_tools_waits_on_asked(run_tools_waits *ring, const ev_head *head, const run_asked *event);
void run_tools_waits_on_start_asked(run_tools_waits *ring, const ev_head *head, const run_start_asked *event);
void run_tools_waits_on_project_asked(run_tools_waits *ring, const ev_head *head, const run_project_asked *event);
void run_tools_waits_on_again_asked(run_tools_waits *ring, const ev_head *head, const run_again_asked *event);
void run_tools_waits_on_answered(run_tools_waits *ring, const ev_head *head, const run_answered *event);
void run_tools_waits_on_started(run_tools_waits *ring, const ev_head *head, const ev_started *event);
void run_tools_patch_on_ready(run_tools_patch *kept, const ev_head *head, const run_patch_ready *event, ev_bytes tail);

__attribute__((warn_unused_result)) const run_tools_waits *run_tools_read_waits(const ev_view *view);
__attribute__((warn_unused_result)) const run_tools_patch *run_tools_read_patch(const ev_view *view);
__attribute__((warn_unused_result)) const run_ledger_book *run_tools_read_ledger(const ev_view *view);
__attribute__((warn_unused_result)) const run_issues_book *run_tools_read_issues(const ev_view *view);
__attribute__((warn_unused_result)) const run_view *run_tools_read_screen(const ev_view *view);
__attribute__((warn_unused_result)) const run_disk_state *run_tools_read_disk(const ev_view *view);

__attribute__((warn_unused_result)) const project_book *run_tools_read_projects(const ev_view *view);
__attribute__((warn_unused_result)) const run_lists_table *run_tools_read_lists(const ev_view *view);

__attribute__((warn_unused_result)) const run_tools_wait *run_tools_wait_of(const run_tools_waits *ring, uint64_t call_seq);
__attribute__((warn_unused_result)) bool run_tools_is_order(uint16_t tool);
__attribute__((warn_unused_result)) bool run_tools_read_listed(args_reader *reader, const project_book *projects, uint32_t *project);
__attribute__((warn_unused_result)) bool run_tools_read_part(args_reader *reader, run_show_read *asked);
__attribute__((warn_unused_result)) bool run_tools_read_start(args_reader *reader, const project_book *projects, run_project_asked *start);
__attribute__((warn_unused_result)) bool run_tools_read_again(args_reader *reader, run_again_asked *asked, core_str_t *note);
__attribute__((warn_unused_result)) bool run_tools_read_order(args_reader *reader, uint16_t tool, run_asked *order);
void run_tools_reply(ev_out *out, uint64_t conn, core_str_t said, uint8_t is_error);

__attribute__((warn_unused_result)) unsigned char *run_tools_emit_call_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) unsigned char *run_tools_emit_again(ev_out *out, const run_again_asked *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) bool run_tools_emit_show(ev_out *out, const run_show_read *event);
__attribute__((warn_unused_result)) bool run_tools_emit_said(ev_out *out, const run_said_read *event);
__attribute__((warn_unused_result)) bool run_tools_emit_asked(ev_out *out, const run_asked *event);
__attribute__((warn_unused_result)) bool run_tools_emit_list_asked(ev_out *out, const run_list_asked *event);
__attribute__((warn_unused_result)) bool run_tools_emit_start(ev_out *out, const run_start_asked *event);
__attribute__((warn_unused_result)) bool run_tools_emit_project(ev_out *out, const run_project_asked *event);

#endif
