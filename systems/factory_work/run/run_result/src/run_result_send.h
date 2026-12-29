#ifndef SYSTEMS_FACTORY_WORK_RUN_RUN_RESULT_SRC_RUN_RESULT_SEND_H
#define SYSTEMS_FACTORY_WORK_RUN_RUN_RESULT_SRC_RUN_RESULT_SEND_H

#include <stdint.h>

#include "systems/factory_work/run/run_result/src/run_result_glue.h"

enum { RUN_RESULT_TARGET_AGENT = 0, RUN_RESULT_TARGET_HARVEST = 1 };

typedef struct run_result_removal {
    uint64_t run_id;
    uint64_t task_id;
    uint64_t seed;
    uint8_t field;
    uint8_t target;
} run_result_removal;

void run_result_send_harvest(ev_out *out, uint64_t run_id, uint64_t task_id, uint8_t field);
void run_result_send_removal(ev_out *out, const run_result_removal *removal);
void run_result_send_clear(ev_out *out, uint64_t run_id, uint64_t task_id);
void run_result_send_scan(ev_out *out, const run_result_slot *slot, uint64_t task_id, uint8_t field);
__attribute__((warn_unused_result)) bool run_result_report_kept(const run_result_slot *slot);
void run_result_send_failed(ev_out *out, uint64_t run_id, uint8_t why);
void run_result_send_unscanned(ev_out *out, const run_result_slot *slot, uint8_t verdict);
void run_result_send_unread(ev_out *out, const run_result_slot *slot, uint8_t verdict);
void run_result_send_check(ev_out *out, const run_result_slot *slot);
void run_result_send_read(ev_out *out, const run_patch_check *asked, const patch_sum *sum, uint8_t verdict);

#endif
