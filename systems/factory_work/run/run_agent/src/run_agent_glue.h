#ifndef SYSTEMS_FACTORY_WORK_RUN_RUN_AGENT_SRC_RUN_AGENT_GLUE_H
#define SYSTEMS_FACTORY_WORK_RUN_RUN_AGENT_SRC_RUN_AGENT_GLUE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evcontract/evcontract.h"
#include "systems/factory_work/run/run_agent/run_agent.h"

typedef struct run_agent_pass {
    uint64_t run_id;
    uint32_t steps_sent;
    uint32_t tools_sent;
    uint32_t usages_sent;
    uint32_t reserved;
    run_agent_tally tally;
    agent_scan scan;
} run_agent_pass;

__attribute__((warn_unused_result)) const run_agent_table *run_agent_read_table(const ev_view *view);
__attribute__((warn_unused_result)) bool run_agent_emit_step(ev_out *out, const run_agent_step *event);
__attribute__((warn_unused_result)) bool run_agent_emit_tool(ev_out *out, const run_agent_tool *event);
__attribute__((warn_unused_result)) bool run_agent_emit_usage(ev_out *out, const run_agent_usage *event);
__attribute__((warn_unused_result)) bool run_agent_emit_ended(ev_out *out, const run_agent_ended *event);
__attribute__((warn_unused_result)) unsigned char *run_agent_emit_read(ev_out *out, const run_agent_read *event, uint32_t tail_bytes);

void run_agent_on_stored(const ev_view *view, const ev_head *head, const proc_output_stored *event, ev_out *out);
void run_agent_on_exited(const ev_view *view, const ev_head *head, const proc_exited *event, ev_out *out);
void run_agent_on_killed(const ev_view *view, const ev_head *head, const proc_killed *event, ev_out *out);
void run_agent_on_timed_out(const ev_view *view, const ev_head *head, const proc_timed_out *event, ev_out *out);
void run_agent_on_unknown(const ev_view *view, const ev_head *head, const proc_unknown *event, ev_out *out);
void run_agent_on_start_refused(const ev_view *view, const ev_head *head, const proc_start_refused *event, ev_out *out);
void run_agent_on_lost(const ev_view *view, const ev_head *head, const run_lost *event, ev_out *out);

void run_agent_table_on_wanted(run_agent_table *agents, const ev_head *head, const run_container_wanted *event);
void run_agent_table_on_read(run_agent_table *agents, const ev_head *head, const run_agent_read *event, ev_bytes tail);
void run_agent_table_on_ended(run_agent_table *agents, const ev_head *head, const run_agent_ended *event);
void run_agent_table_on_refused(run_agent_table *agents, const ev_head *head, const run_refused *event);

#endif
