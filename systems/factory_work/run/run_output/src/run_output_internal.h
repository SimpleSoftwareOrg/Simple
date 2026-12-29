#ifndef SYSTEMS_FACTORY_WORK_RUN_RUN_OUTPUT_SRC_RUN_OUTPUT_INTERNAL_H
#define SYSTEMS_FACTORY_WORK_RUN_RUN_OUTPUT_SRC_RUN_OUTPUT_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/proc/catalog/proc_catalog.h"
#include "lib/rt/evcontract/evcontract.h"
#include "systems/factory_work/run/run_keep/run_keep.h"
#include "systems/factory_work/run/run_output/run_output.h"

enum { RUN_OUTPUT_NEWLINE = 0x0a, RUN_OUTPUT_STEP_SHIFT = 62 };

__attribute__((warn_unused_result)) bool run_output_stream_ok(uint8_t stream);
void run_output_on_stored(const ev_view *view, const ev_head *head, const proc_output_stored *event, ev_out *out);
void run_output_on_wanted(const ev_view *view, const ev_head *head, const run_output_wanted *event, ev_out *out);
void run_output_on_read(const ev_view *view, const ev_head *head, const run_output_read *event, ev_out *out);
void run_output_index_on_indexed(run_output_index *outputs, const ev_head *head, const run_output_indexed *event);
void run_output_index_on_dropped(run_output_index *outputs, const ev_head *head, const run_output_dropped *event);

__attribute__((warn_unused_result)) const run_output_index *run_output_read_index(const ev_view *view);
__attribute__((warn_unused_result)) const run_table *run_output_read_table(const ev_view *view);
__attribute__((warn_unused_result)) bool run_output_emit_indexed(ev_out *out, const run_output_indexed *event);
__attribute__((warn_unused_result)) bool run_output_emit_dropped(ev_out *out, const run_output_dropped *event);
__attribute__((warn_unused_result)) bool run_output_emit_read(ev_out *out, const run_output_read *event);
__attribute__((warn_unused_result)) unsigned char *run_output_emit_window(ev_out *out, const run_output_window *event, uint32_t tail_bytes);

#endif
