#include "systems/venue/feedback/requests/src/requests_glue.h"
#include "systems/venue/feedback/requests/tests/requests_direct.h"

#include <string.h>

static unsigned char *direct_reserve(ev_out *out, uint16_t kind, uint32_t length) {
    direct_sink *sink = out->host;
    uint32_t index = sink->reserves++;
    if (index >= DIRECT_RECORDS || length > DIRECT_RECORD_BYTES) return NULL;
    sink->kinds[index] = kind;
    sink->lengths[index] = length;
    return sink->bytes[index];
}

static void direct_commit(ev_out *out) {
    direct_sink *sink = out->host;
    sink->commits++;
}

static const ev_handler *direct_find(uint16_t kind) {
    for (uint32_t index = 0; index < requests_module.handler_count; index++) {
        if (requests_module.handlers[index].kind == kind) return &requests_module.handlers[index];
    }
    return NULL;
}

static const ev_out_ops direct_out_ops = {.reserve = direct_reserve, .commit = direct_commit};

void requests_direct_run(const direct_call *call, direct_sink *sink) {
    ev_view_read reads[1] = {{.state = call->book, .bytes = sizeof(requests_book)}};
    ev_view view = {.reads = reads, .read_count = call->book == NULL ? 0u : 1u, .tail = call->tail,
                    .tail_bytes = call->tail_bytes};
    ev_out out = {.ops = &direct_out_ops, .host = sink};
    ev_head head = {.len = call->payload_bytes, .kind = call->kind, .seq = 1, .time_us = call->time_us};
    const ev_handler *handler = direct_find(call->kind);
    memset(sink, 0, sizeof *sink);
    if (handler != NULL) handler->handle(&view, &head, call->payload, &out);
}

static void requests_fold_tail(requests_book *book, const ev_head *head, const unsigned char *payload) {
    uint32_t fixed = 0;
    if (head->kind == FEEDBACK_OPENED) {
        feedback_opened event;
        fixed = sizeof event;
        memcpy(&event, payload, fixed);
        requests_book_on_opened(book, head, &event, (ev_bytes){payload + fixed, head->len - fixed, 0});
    } else if (head->kind == FEEDBACK_EDITED) {
        feedback_edited event;
        fixed = sizeof event;
        memcpy(&event, payload, fixed);
        requests_book_on_edited(book, head, &event, (ev_bytes){payload + fixed, head->len - fixed, 0});
    } else if (head->kind == FEEDBACK_STATUS_SET) {
        feedback_status_set event;
        fixed = sizeof event;
        memcpy(&event, payload, fixed);
        requests_book_on_status_set(book, head, &event, (ev_bytes){payload + fixed, head->len - fixed, 0});
    }
}

void requests_direct_fold(requests_book *book, const direct_call *call) {
    ev_head head = {.len = call->payload_bytes, .kind = call->kind, .seq = 1, .time_us = call->time_us};
    if (call->kind == FEEDBACK_COMMENTED) {
        feedback_commented event;
        uint32_t fixed = sizeof event;
        const unsigned char *raw = call->payload;
        memcpy(&event, raw, fixed);
        requests_book_on_commented(book, &head, &event, (ev_bytes){raw + fixed, head.len - fixed, 0});
    } else if (call->kind == FEEDBACK_REJECTED) {
        feedback_rejected event;
        memcpy(&event, call->payload, sizeof event);
        requests_book_on_rejected(book, &head, &event);
    } else {
        requests_fold_tail(book, &head, call->payload);
    }
}
