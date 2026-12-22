#ifndef SYSTEMS_FACTORY_WORK_RUN_RUN_DISCARD_SRC_RUN_DISCARD_SEND_H
#define SYSTEMS_FACTORY_WORK_RUN_RUN_DISCARD_SRC_RUN_DISCARD_SEND_H

#include <stdint.h>

#include "systems/factory_work/run/run_discard/src/run_discard_glue.h"

void run_discard_send_step(ev_out *out, const run_discard_slot *slot);
void run_discard_send_done(ev_out *out, uint64_t run_id, uint8_t reason);

#endif
