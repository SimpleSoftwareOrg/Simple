#include <stddef.h>
#include <stdint.h>

#include "lib/mod/nodework/nodeplace/src/nodeplace_glue.h"
#include "lib/mod/nodework/nodeplace/src/nodeplace_internal.h"

void nodeplace_on_look(const ev_view *view, const ev_head *head, const nodework_look *event, ev_out *out) {
    const nodeplace_setup *setup = nodeplace_read_setup(view);
    nodeplace_request request = {.book = nodeplace_read_book(view), .arrivals = nodeplace_read_arrivals(view),
                                 .now_us = head->time_us};
    uint32_t bytes = 0;
    nodeplace_scratch *scratch = ev_scratch(out, &bytes);
    uint32_t count;
    (void)event;
    if (setup == NULL || request.book == NULL || request.arrivals == NULL || bytes != sizeof *scratch) return;
    request.rule = nodeplace_rule_of(setup->rule);
    if (request.rule == NULL || setup->cluster == 0) return;
    request.nodes = scratch->nodes;
    count = nodeplace_choose(&request, scratch->answers);
    for (uint32_t index = 0; index < count; index++) {
        const nodeplace_answer *answer = &scratch->answers[index];
        nodework_placed placed = {.job = answer->job, .cluster = setup->cluster, .epoch = NODEBOOK_EPOCH, .node = answer->node};
        (void)nodeplace_emit_placed(out, &placed);
    }
}
