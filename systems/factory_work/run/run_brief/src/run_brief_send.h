#ifndef SYSTEMS_FACTORY_WORK_RUN_RUN_BRIEF_SRC_RUN_BRIEF_SEND_H
#define SYSTEMS_FACTORY_WORK_RUN_RUN_BRIEF_SRC_RUN_BRIEF_SEND_H

#include <stdint.h>

#include "systems/factory_work/run/run_brief/src/run_brief_glue.h"

void run_brief_send_step(ev_out *out, const run_brief_slot *slot, uint8_t step);
void run_brief_send_blob(ev_out *out, const run_brief_slot *slot, uint8_t step, const uint8_t *hash);
void run_brief_send_failed(ev_out *out, const run_brief_slot *slot, uint8_t step, uint8_t why);
void run_brief_send_ready(ev_out *out, const run_brief_slot *slot);

#endif
