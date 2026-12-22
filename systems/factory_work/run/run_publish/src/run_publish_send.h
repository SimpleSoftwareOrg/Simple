#ifndef SYSTEMS_FACTORY_WORK_RUN_RUN_PUBLISH_SRC_RUN_PUBLISH_SEND_H
#define SYSTEMS_FACTORY_WORK_RUN_RUN_PUBLISH_SRC_RUN_PUBLISH_SEND_H

#include <stddef.h>
#include <stdint.h>

#include "systems/factory_work/run/run_publish/src/run_publish_glue.h"

typedef struct run_publish_store {
    uint64_t starts;
    uint64_t stream;
    const char *text;
    size_t len;
} run_publish_store;

void run_publish_send_step(ev_out *out, const run_publish_slot *slot, uint8_t step);
void run_publish_send_failed(ev_out *out, const run_publish_slot *slot, uint8_t why);
void run_publish_send_done(ev_out *out, const run_publish_slot *slot);
void run_publish_send_store(ev_out *out, const run_publish_store *store);

#endif
