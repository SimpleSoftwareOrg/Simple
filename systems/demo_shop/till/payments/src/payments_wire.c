#include <stddef.h>
#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "systems/demo_shop/till/payments/src/payments_glue.h"

enum { PAYMENTS_TAIL_BYTES = 192, DRIVER_ANSWERED = 0, DRIVER_AGAIN = 9 };

enum { STATUS_OK = 200, STATUS_CREATED = 201, STATUS_NOT_PAID = 402 };

static const char PAY_HOST[] = "pay.shop.invalid";
static const char PAY_TYPE[] = "application/x-www-form-urlencoded";

static uint32_t part_of(const core_buf_t *tail, size_t *from) {
    size_t len = core_buf_len(tail) - *from;
    *from += len;
    return len & UINT16_MAX;
}

static void put_text(core_buf_t *tail, const char *text) {
    core_buf_put_str(tail, core_str_from_cstr(text));
}

static void put_body(core_buf_t *tail, const payments_item *item) {
    put_text(tail, "payment=");
    core_buf_put_u64(tail, item->payment);
    put_text(tail, "&cents=");
    core_buf_put_u64(tail, item->cents);
}

static void put_tail(core_buf_t *tail, outcall_request *fixed, const payments_item *item, bool paying) {
    size_t from = 0;
    put_text(tail, paying ? "POST" : "GET");
    fixed->method_bytes = part_of(tail, &from) & UINT16_MAX;
    put_text(tail, PAY_HOST);
    fixed->host_bytes = part_of(tail, &from) & UINT16_MAX;
    put_text(tail, paying ? "/payments" : "/payments/");
    if (!paying) core_buf_put_u64(tail, item->payment);
    fixed->path_bytes = part_of(tail, &from) & UINT16_MAX;
    if (!paying) return;
    put_text(tail, PAY_TYPE);
    fixed->type_bytes = part_of(tail, &from) & UINT16_MAX;
    put_body(tail, item);
    fixed->body_bytes = part_of(tail, &from);
}

bool payments_send_request(ev_out *out, const ev_head *head, const outcall_go *event, const payments_item *item) {
    char storage[PAYMENTS_TAIL_BYTES];
    core_buf_t tail;
    outcall_request fixed = {.starts = event->starts, .go_seq = head->seq, .start_by_us = event->start_by_us,
                             .deadline_us = event->deadline_us, .budget_ms = PAYMENTS_BUDGET_MS,
                             .answer_max = PAYMENTS_ANSWER_MAX};
    unsigned char *place;
    size_t len;
    if (!core_buf_init(&tail, storage, sizeof storage)) return false;
    put_tail(&tail, &fixed, item, event->operation == TILL_OPERATION_PAY);
    len = core_buf_len(&tail);
    if (core_buf_overflow(&tail)) return false;
    place = payments_emit_outcall_request(out, &fixed, len & UINT16_MAX);
    if (place == NULL) return false;
    memcpy(place, storage, len);
    ev_commit(out);
    return true;
}

static uint8_t outcome_of(const outcall_answered *event) {
    if (event->outcome == DRIVER_ANSWERED) {
        if (event->status == STATUS_OK || event->status == STATUS_CREATED) return OUTCALL_OUTCOME_OK;
        return event->status == STATUS_NOT_PAID ? OUTCALL_OUTCOME_REFUSED : OUTCALL_OUTCOME_BAD_ANSWER;
    }
    if (event->exchanged == 0u && event->outcome < DRIVER_AGAIN) return OUTCALL_OUTCOME_UNREACHABLE;
    return OUTCALL_OUTCOME_UNKNOWN;
}

outcall_result payments_result_of(const outcall_answered *event) {
    outcall_result result = {.go_seq = event->go_seq, .outcome = outcome_of(event)};
    result.http_status = event->status <= OUTCALL_STATUS_MAX ? event->status : 0u;
    result.exchanged = event->exchanged == 0u && event->outcome != DRIVER_ANSWERED ? 0u : 1u;
    return result;
}
