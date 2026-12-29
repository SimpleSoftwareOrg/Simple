#ifndef SYSTEMS_FACTORY_WORK_RUN_RUN_ISSUES_SRC_RUN_ISSUES_GLUE_H
#define SYSTEMS_FACTORY_WORK_RUN_RUN_ISSUES_SRC_RUN_ISSUES_GLUE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evcontract/evcontract.h"
#include "systems/factory_work/run/run_issues/run_issues.h"

__attribute__((warn_unused_result)) const run_issues_book *run_issues_read_book(const ev_view *view);
__attribute__((warn_unused_result)) const run_lists_table *run_issues_read_lists(const ev_view *view);
__attribute__((warn_unused_result)) unsigned char *run_issues_emit_want(ev_out *out, const run_wanted *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) unsigned char *run_issues_emit_listed(ev_out *out, const run_issues_listed *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) unsigned char *run_issues_emit_project(ev_out *out, const run_project_issues *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) bool run_issues_emit_check(ev_out *out, const run_list_check *event);
__attribute__((warn_unused_result)) bool run_issues_emit_failed(ev_out *out, const run_issues_failed *event);
__attribute__((warn_unused_result)) bool run_issues_emit_ask(ev_out *out, const run_issues_wanted *event);

void run_issues_on_boot(const ev_view *view, const ev_head *head, const ev_started *event, ev_out *out);
void run_issues_on_wanted(const ev_view *view, const ev_head *head, const run_issues_wanted *event, ev_out *out);
void run_issues_on_stored(const ev_view *view, const ev_head *head, const proc_output_stored *event, ev_out *out);
void run_issues_on_exited(const ev_view *view, const ev_head *head, const proc_exited *event, ev_out *out);
void run_issues_on_killed(const ev_view *view, const ev_head *head, const proc_killed *event, ev_out *out);
void run_issues_on_timed_out(const ev_view *view, const ev_head *head, const proc_timed_out *event, ev_out *out);
void run_issues_on_unknown(const ev_view *view, const ev_head *head, const proc_unknown *event, ev_out *out);
void run_issues_on_start_refused(const ev_view *view, const ev_head *head, const proc_start_refused *event, ev_out *out);
void run_issues_on_refused(const ev_view *view, const ev_head *head, const run_refused *event, ev_out *out);
void run_issues_on_lost(const ev_view *view, const ev_head *head, const run_lost *event, ev_out *out);
void run_issues_on_lists(const ev_view *view, const ev_head *head, const run_list_asked *event, ev_out *out);
void run_issues_on_check(const ev_view *view, const ev_head *head, const run_list_check *event, ev_out *out);

void run_issues_book_on_wanted(run_issues_book *book, const ev_head *head, const run_issues_wanted *event);
void run_issues_book_on_listed(run_issues_book *book, const ev_head *head, const run_issues_listed *event, ev_bytes tail);
void run_issues_book_on_failed(run_issues_book *book, const ev_head *head, const run_issues_failed *event);
void run_issues_book_on_exited(run_issues_book *book, const ev_head *head, const proc_exited *event);

void run_issues_lists_on_asked(run_lists_table *table, const ev_head *head, const run_list_asked *event);
void run_issues_lists_on_issues(run_lists_table *table, const ev_head *head, const run_project_issues *event, ev_bytes tail);
void run_issues_lists_on_stored(run_lists_table *table, const ev_head *head, const proc_output_stored *event);
void run_issues_lists_on_exited(run_lists_table *table, const ev_head *head, const proc_exited *event);
void run_issues_lists_on_killed(run_lists_table *table, const ev_head *head, const proc_killed *event);
void run_issues_lists_on_timed_out(run_lists_table *table, const ev_head *head, const proc_timed_out *event);
void run_issues_lists_on_unknown(run_lists_table *table, const ev_head *head, const proc_unknown *event);
void run_issues_lists_on_start_refused(run_lists_table *table, const ev_head *head, const proc_start_refused *event);
void run_issues_lists_on_refused(run_lists_table *table, const ev_head *head, const run_refused *event);
void run_issues_lists_on_lost(run_lists_table *table, const ev_head *head, const run_lost *event);

#endif
