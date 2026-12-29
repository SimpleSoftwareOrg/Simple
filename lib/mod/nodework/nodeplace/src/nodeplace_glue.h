#ifndef LIB_MOD_NODEWORK_NODEPLACE_SRC_NODEPLACE_GLUE_H
#define LIB_MOD_NODEWORK_NODEPLACE_SRC_NODEPLACE_GLUE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/nodework/catalog/nodebook_book.h"
#include "lib/mod/nodework/catalog/nodework_catalog.h"
#include "lib/mod/nodework/nodeplace/nodeplace.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/rt/evdecl/evdecl.h"

enum {
    NODEPLACE_SLOT_LOOK = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 0,
    NODEPLACE_SLOT_PLACED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 1,
    NODEPLACE_SLOT_JOB_WANTED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 2,
    NODEPLACE_SLOT_ENDED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 3,
    NODEPLACE_SLOT_JOB_DROPPED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 4
};

typedef struct nodeplace_scratch {
    nodeplace_node nodes[NODEBOOK_NODES];
    nodeplace_job jobs[NODEBOOK_JOBS];
    nodeplace_answer answers[NODEPLACE_MOST];
} nodeplace_scratch;

__attribute__((warn_unused_result)) const nodebook_state *nodeplace_read_book(const ev_view *view);
__attribute__((warn_unused_result)) const nodeplace_setup *nodeplace_read_setup(const ev_view *view);
__attribute__((warn_unused_result)) const nodeplace_arrivals *nodeplace_read_arrivals(const ev_view *view);
__attribute__((warn_unused_result)) bool nodeplace_emit_placed(ev_out *out, const nodework_placed *event);

void nodeplace_on_look(const ev_view *view, const ev_head *head, const nodework_look *event, ev_out *out);
void nodeplace_arrivals_on_job_wanted(nodeplace_arrivals *arrivals, const ev_head *head, const nodework_job_wanted *event);
void nodeplace_arrivals_on_ended(nodeplace_arrivals *arrivals, const ev_head *head, const nodework_ended *event);
void nodeplace_arrivals_on_job_dropped(nodeplace_arrivals *arrivals, const ev_head *head, const nodework_job_dropped *event);

#endif
