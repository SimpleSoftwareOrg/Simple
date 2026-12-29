#ifndef SYSTEMS_FACTORY_WORK_RUN_RUN_ORDER_SRC_RUN_ORDER_GLUE_H
#define SYSTEMS_FACTORY_WORK_RUN_RUN_ORDER_SRC_RUN_ORDER_GLUE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/project/catalog/project_book.h"
#include "lib/rt/evcontract/evcontract.h"
#include "systems/factory_work/run/run_order/run_order.h"
#include "systems/factory_work/run/run_screen/run_screen.h"

__attribute__((warn_unused_result)) const run_ledger_book *run_order_read_ledger(const ev_view *view);
__attribute__((warn_unused_result)) const run_issues_book *run_order_read_issues(const ev_view *view);
__attribute__((warn_unused_result)) const run_view *run_order_read_screen(const ev_view *view);
__attribute__((warn_unused_result)) const project_book *run_order_read_projects(const ev_view *view);
__attribute__((warn_unused_result)) bool run_order_emit_answered(ev_out *out, const run_answered *event);
__attribute__((warn_unused_result)) unsigned char *run_order_emit_follows(ev_out *out, const run_follows *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) bool run_order_emit_limits(ev_out *out, const run_limits_set *event);
__attribute__((warn_unused_result)) bool run_order_emit_place(ev_out *out, const run_place_set *event);
__attribute__((warn_unused_result)) bool run_order_emit_project(ev_out *out, const run_project_set *event);
__attribute__((warn_unused_result)) bool run_order_emit_reached(ev_out *out, const run_limits_reached *event);
__attribute__((warn_unused_result)) bool run_order_emit_brief(ev_out *out, const run_brief_wanted *event);
__attribute__((warn_unused_result)) bool run_order_emit_stop(ev_out *out, const run_container_stop *event);
__attribute__((warn_unused_result)) unsigned char *run_order_emit_publish(ev_out *out, const run_publish_wanted *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) bool run_order_emit_discard(ev_out *out, const run_discard_wanted *event);
__attribute__((warn_unused_result)) bool run_order_emit_issues(ev_out *out, const run_issues_wanted *event);

void run_order_on_asked(const ev_view *view, const ev_head *head, const run_asked *event, ev_out *out);
void run_order_on_start_asked(const ev_view *view, const ev_head *head, const run_start_asked *event, ev_out *out);
void run_order_on_project_asked(const ev_view *view, const ev_head *head, const run_project_asked *event, ev_out *out);
void run_order_on_again_asked(const ev_view *view, const ev_head *head, const run_again_asked *event, ev_out *out);
void run_order_on_agent_read(const ev_view *view, const ev_head *head, const run_agent_read *event, ev_out *out);
void run_order_on_pull_seen(const ev_view *view, const ev_head *head, const run_pull_seen *event, ev_out *out);

#endif
