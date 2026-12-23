#include <string.h>

#include "systems/posting/channels/telegram/src/telegram_glue.h"

typedef struct tg_parse_room {
    unsigned char json[TELEGRAM_PARSE_JSON_SCRATCH];
    telegram_parsed parsed;
    char safe[CHANNELS_REFUSAL_TEXT_MAX];
    posting_content_view content;
} tg_parse_room;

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

static void emit_refusal_if_any(ev_out *evout, const telegram_go_slot *slot, const telegram_parsed *parsed,
                                char safe[CHANNELS_REFUSAL_TEXT_MAX]) {
    channels_refusal_text ref = {.go_seq = parsed->result.go_seq, .call = slot->call,
                                 .http_status = parsed->result.http_status, .channel = slot->channel};
    uint8_t outcome = parsed->result.outcome;
    uint8_t safe_len;
    unsigned char *tail;
    if (parsed->desc_bytes == 0 || (outcome != OUTCALL_OUTCOME_REFUSED && outcome != OUTCALL_OUTCOME_TOO_LARGE)) return;
    safe_len = channels_sanitize_refusal(parsed->description, parsed->desc_bytes, safe);
    if (safe_len == 0) return;
    memcpy(ref.pub_id, slot->pub_id, CHANNELS_ID_BYTES);
    ref.text_bytes = safe_len;
    tail = telegram_emit_refusal(evout, &ref, safe_len);
    if (tail == NULL) return;
    memcpy(tail, safe, safe_len);
    ev_commit(evout);
}

static core_str_t chat_of(const ev_view *view, const telegram_go_slot *slot, posting_content_view *content) {
    if (!posting_content_lookup(telegram_read_content(view), slot->pub_id, content) || content->place_moved != 0) {
        return (core_str_t){NULL, 0};
    }
    return posting_content_find_route_id(content, EDITORIAL_ROUTE_ID_CHAT);
}

static bool run_parse(const ev_view *evview, const telegram_go_slot *slot, const outcall_answered *event,
                      ev_out *evout) {
    uint32_t scratch_bytes = 0;
    void *scratch = ev_scratch(evout, &scratch_bytes);
    tg_parse_room *room = scratch;
    telegram_ref call_ref;
    telegram_parse_input input;
    if (room == NULL || scratch_bytes < sizeof *room) return false;
    init_input(slot, event, &call_ref, &input);
    input.chat = chat_of(evview, slot, &room->content);
    input.body = body_of(evview, event);
    input.scratch = room->json;
    if (!telegram_parse_answer(&input, &room->parsed)) return false;
    emit_refusal_if_any(evout, slot, &room->parsed, room->safe);
    (void)telegram_emit_result(evout, &room->parsed.result);
    return true;
}

void telegram_on_answered(const ev_view *evview, const ev_head *head, const outcall_answered *event, ev_out *evout) {
    const telegram_go_slot *slot = find_go(telegram_read_gos(evview), event->go_seq);
    (void)head;
    if (slot == NULL) return;
    (void)run_parse(evview, slot, event, evout);
}
