#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/mcpserve/reply/src/reply_internal.h"
#include "lib/view/served/served.h"

void reply_answer_call(reply_work *work, const reply_call *call, const reply_verdict *verdict) {
    reply_stored stored;
    const mcpserve_pending *pending = &call->pending;
    served_list list = {work->table, &work->scratch->server.server};
    served_pair places = {0, 0};
    work->conn = pending->conn;
    if (!reply_call_parts(call, &stored) ||
        reply_headers_damaged(pending->headers, pending->version_bytes, pending->method_bytes, pending->name_bytes) ||
        !served_build(&work->scratch->server, work->table, SERVED_EVERY_SYSTEM, SERVED_EVERY_ACTION) ||
        !served_places_of(&list, (served_pair){pending->family, pending->action}, &places)) {
        reply_send_bare(work, REPLY_STATUS_FAILED);
        return;
    }
    mcpwrap_reply reply = {reply_request_of(pending->headers, &stored), stored.parts[REPLY_PART_ID], places.family, places.action,
                           verdict->is_error, verdict->failed, {0}, verdict->text};
    reply_send_reply(work, &reply);
}
