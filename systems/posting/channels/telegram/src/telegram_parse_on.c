#include <string.h>

#include "systems/posting/channels/telegram/src/telegram_glue.h"

static const telegram_go_slot *find_go(const telegram_go_table *table, uint64_t go_seq) {
    if (table == NULL) return NULL;
    for (uint32_t index = 0; index < TELEGRAM_GO_SLOTS; index++) {
        const telegram_go_slot *slot = &table->slots[index];
        if (slot->used != 0 && slot->answered == 0 && slot->go_seq == go_seq) return slot;
    }
    return NULL;
}

static core_str_t body_of(const ev_view *view, const outcall_answered *event) {
    uint32_t blob_bytes = 0;
    const unsigned char *blob_ptr;
    uint32_t tail_bytes = 0;
    const unsigned char *tail_ptr;
    uint32_t plain_sum = (uint32_t)event->plain_bytes_1 + event->plain_bytes_2 +
                         event->plain_bytes_3 + event->plain_bytes_4;
    if (event->in_blob != 0) {
        blob_ptr = ev_view_blob(view, event->blob_hash, &blob_bytes);
        if (blob_ptr == NULL || blob_bytes != event->body_bytes) return (core_str_t){NULL, 0};
        return (core_str_t){(const char *)blob_ptr, blob_bytes};
    }
    tail_ptr = ev_view_tail(view, &tail_bytes);
    if (tail_ptr == NULL || plain_sum > tail_bytes || tail_bytes - plain_sum < event->body_bytes) {
        return (core_str_t){NULL, 0};
    }
    return (core_str_t){(const char *)(tail_ptr + plain_sum), event->body_bytes};
}

static void init_input(const telegram_go_slot *slot, const outcall_answered *event,
                       telegram_ref *call_ref, telegram_parse_input *input) {
    memset(call_ref, 0, sizeof *call_ref);
    call_ref->bytes = slot->ref_bytes;
    if (slot->ref_bytes > 0) memcpy(call_ref->value, slot->ref, slot->ref_bytes);
    memset(input, 0, sizeof *input);
    input->operation = slot->operation;
    input->event = event;
    input->call_ref = call_ref;
    input->scratch_cap = TELEGRAM_PARSE_JSON_SCRATCH;
}

void telegram_on_answered(const ev_view *view, const ev_head *head, const outcall_answered *event, ev_out *out) {
    const telegram_go_slot *slot = find_go(telegram_read_gos(view), event->go_seq);
    uint32_t scratch_bytes = 0;
    unsigned char *scratch = ev_scratch(out, &scratch_bytes);
    telegram_ref call_ref;
    telegram_parse_input input;
    telegram_parsed parsed;
    (void)head;
    if (slot == NULL || scratch == NULL || scratch_bytes < TELEGRAM_PARSE_JSON_SCRATCH) return;
    init_input(slot, event, &call_ref, &input);
    input.body = body_of(view, event);
    input.scratch = scratch;
    if (!telegram_parse_answer(&input, &parsed)) return;
    (void)telegram_emit_result(out, &parsed.result);
}
