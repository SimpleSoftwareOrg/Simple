#include <string.h>

#include "lib/base/core/units.h"
#include "systems/posting/channels/instagram/src/instagram_glue.h"

static instagram_request_work *req_work_of(ev_out *out) {
    uint32_t bytes = 0;
    void *scratch = ev_scratch(out, &bytes);
    if (scratch == NULL || bytes < sizeof(instagram_request_work)) return NULL;
    return scratch;
}

static instagram_parse_work *parse_work_of(ev_out *out) {
    uint32_t bytes = 0;
    void *scratch = ev_scratch(out, &bytes);
    if (scratch == NULL || bytes < sizeof(instagram_parse_work)) return NULL;
    return scratch;
}

uint32_t instagram_refuse_code(instagram_refuse_reason reason) {
    static const uint8_t CODE_MAP[INSTAGRAM_REFUSE_BAD_USER_ID + 1u] = {
        0u, 4u, 1u, 2u, 2u, 2u, 3u, 3u, 3u, 4u, 3u, 2u, 2u, 2u, 3u, 5u, 6u, 4u};
    if ((uint32_t)reason > (uint32_t)INSTAGRAM_REFUSE_BAD_USER_ID) return CHANNELS_REFUSE_CONTENT_MISSING;
    return CODE_MAP[reason];
}

static void emit_refused(ev_out *evout, const ev_head *head, instagram_refuse_reason reason) {
    outcall_result result;
    channels_done_arg done;
    memset(&result, 0, sizeof result);
    memset(&done, 0, sizeof done);
    done.flags = CHANNELS_DONE_FLAG_NOT_SENT;
    done.error_code = instagram_refuse_code(reason);
    result.go_seq = head->seq;
    result.outcome = reason == INSTAGRAM_REFUSE_BODY_TOO_LONG ? OUTCALL_OUTCOME_TOO_LARGE : OUTCALL_OUTCOME_REFUSED;
    memcpy(result.done_arg, &done, sizeof done);
    instagram_emit_result(evout, &result);
}

static void emit_ig_request(ev_out *evout, const ev_head *head, const outcall_go *event,
                            instagram_request_work *work) {
    outcall_request fixed;
    unsigned char *tail;
    uint32_t tail_len = instagram_req_tail_bytes(work, event->operation);
    if (tail_len > OUTCALL_TAIL_MAX) { emit_refused(evout, head, INSTAGRAM_REFUSE_BODY_TOO_LONG); return; }
    instagram_req_fixed_of(work, head, event, &fixed);
    tail = instagram_emit_request(evout, &fixed, tail_len);
    if (tail == NULL) return;
    instagram_req_tail_of(work, event->operation, tail);
    ev_commit(evout);
}

void instagram_on_go(const ev_view *evview, const ev_head *head, const outcall_go *event, ev_out *evout) {
    instagram_request_work *work;
    channels_call_arg arg;
    const instagram_calls *calls = instagram_read_calls(evview);
    const posting_content_view *content = NULL;
    instagram_refuse_reason reason = INSTAGRAM_REFUSE_NONE;
    if (event->service != INSTAGRAM_SERVICE) return;
    work = req_work_of(evout);
    if (work == NULL) { emit_refused(evout, head, INSTAGRAM_REFUSE_BODY_TOO_LONG); return; }
    memcpy(&arg, event->arg, sizeof arg);
    const posting_content_call call = {.pub_id = arg.pub_id, .time_us = head->time_us, .operation = event->operation};
    if (posting_content_lookup_to_call(instagram_read_content(evview), &call, &work->view_room)) content = &work->view_room;
    work->carousel = calls != NULL ? &calls->carousel : NULL;
    if (!instagram_req_build_into(work, content, event, &reason)) {
        emit_refused(evout, head, reason);
        return;
    }
    emit_ig_request(evout, head, event, work);
}

static const instagram_call_record *find_call(const instagram_calls *calls, uint64_t go_seq) {
    for (size_t idx = 0; idx < INSTAGRAM_CALLS_MAX; idx++) {
        const instagram_call_record *row = &calls->rows[idx];
        if (row->go_seq == go_seq && go_seq != 0 && row->answered == 0) return row;
    }
    return NULL;
}

static core_str_t body_of(const ev_view *view, const outcall_answered *event) {
    uint32_t bytes = 0;
    const unsigned char *raw;
    if (event->in_blob != 0) {
        raw = ev_view_blob(view, event->blob_hash, &bytes);
        return raw == NULL ? (core_str_t){NULL, 0} : (core_str_t){(const char *)raw, bytes};
    }
    if (event->body_bytes == 0) return (core_str_t){"", 0};
    raw = ev_view_tail(view, &bytes);
    if (raw == NULL || event->body_bytes > bytes) return (core_str_t){NULL, 0};
    return (core_str_t){(const char *)raw, event->body_bytes};
}

static void emit_ig_refusal(ev_out *evout, const instagram_call_record *row, instagram_parse_outcome *outcome) {
    channels_refusal_text ref = {.go_seq = outcome->result.go_seq, .call = row->call,
                                 .http_status = outcome->result.http_status, .channel = row->channel};
    unsigned char *tail;
    uint8_t safe_bytes;
    if (outcome->result.outcome != OUTCALL_OUTCOME_REFUSED || outcome->refusal_bytes == 0) return;
    safe_bytes = channels_sanitize_refusal(outcome->refusal_text, outcome->refusal_bytes, outcome->refusal_text);
    if (safe_bytes == 0) return;
    memcpy(ref.pub_id, row->pub_id, CHANNELS_ID_BYTES);
    ref.text_bytes = safe_bytes;
    tail = instagram_emit_refusal(evout, &ref, safe_bytes);
    if (tail == NULL) return;
    memcpy(tail, outcome->refusal_text, safe_bytes);
    ev_commit(evout);
}

static void emit_ig_address(ev_out *evout, const instagram_call_record *row,
                            const instagram_parse_outcome *outcome) {
    channels_address address;
    uint16_t url_bytes = 0;
    unsigned char *tail;
    if (outcome->result.outcome != OUTCALL_OUTCOME_OK) return;
    if (outcome->permalink_bytes == 0 || outcome->permalink_bytes > CHANNELS_ADDRESS_MAX) return;
    if (!channels_address_valid(outcome->permalink, outcome->permalink_bytes)) return;
    memset(&address, 0, sizeof address);
    memcpy(address.pub_id, row->pub_id, CHANNELS_ID_BYTES);
    memcpy(&url_bytes, &outcome->permalink_bytes, sizeof url_bytes);
    address.url_bytes = url_bytes;
    address.channel = row->channel;
    tail = instagram_emit_address(evout, &address, outcome->permalink_bytes);
    if (tail == NULL) return;
    memcpy(tail, outcome->permalink, outcome->permalink_bytes);
    ev_commit(evout);
}

static bool put_ig_prefix(const posting_content_view *item, instagram_check_target *room) {
    size_t copy_len = item->text.len;
    if (room->start_utc == 0 || item->approved_edit == 0 || item->text.ptr == NULL || copy_len == 0) return false;
    if (copy_len > INSTAGRAM_CHECK_PREFIX_BYTES) copy_len = INSTAGRAM_CHECK_PREFIX_BYTES;
    room->prefix_bytes = posting_media_to_u8(copy_len);
    room->has_target = 1u;
    memcpy(room->prefix, item->text.ptr, copy_len);
    return true;
}

static const instagram_check_target *fill_ig_check_target(const ev_view *evview, const instagram_call_record *row,
                                                          instagram_parse_work *work,
                                                          instagram_check_target *room) {
    const posting_content_view *item = &work->view_room;
    if (row->operation != CHANNELS_OP_CHECK || row->step == CHANNELS_STEP_CONTAINER) return NULL;
    if (!posting_content_lookup(instagram_read_content(evview), row->pub_id, &work->view_room)) return NULL;
    memset(room, 0, sizeof *room);
    work->look = (chan_whose_look){.content = instagram_read_content(evview), .pub_id = row->pub_id};
    room->by_name = item->has_remote_id;
    room->has_target = item->has_remote_id;
    room->start_utc = chan_sends_from(instagram_read_sends(evview), row->pub_id);
    return item->has_remote_id != 0 || put_ig_prefix(item, room) ? room : NULL;
}

static bool nonzero_id(const uint8_t *value) {
    for (size_t index = 0; index < CHANNELS_ID_BYTES; index++) {
        if (value[index] != 0) return true;
    }
    return false;
}

static uint8_t media_count_for(const ev_view *evview, const instagram_call_record *row, instagram_parse_work *work) {
    uint8_t count;
    if (!nonzero_id(row->pub_id)) return 0;
    if (!posting_content_lookup(instagram_read_content(evview), row->pub_id, &work->view_room)) return 0;
    count = work->view_room.image_count;
    return count <= INSTAGRAM_CAROUSEL_MAX ? count : 0;
}

static uint8_t place_is_moved(const ev_view *evview, const instagram_call_record *row, instagram_parse_work *work) {
    const posting_content_state *content = instagram_read_content(evview);
    if (row->operation != CHANNELS_OP_CHECK || !posting_content_lookup(content, row->pub_id, &work->view_room)) return 0;
    return posting_content_place_held(content, row->pub_id) ? 0u : 1u;
}

static void instagram_on_answered_answer(ev_out *evout, const instagram_call_record *row,
                                         instagram_parse_input *input, instagram_parse_work *work) {
    instagram_parse_answer(input, &work->outcome);
    emit_ig_refusal(evout, row, &work->outcome);
    emit_ig_address(evout, row, &work->outcome);
    instagram_emit_result(evout, &work->outcome.result);
}

void instagram_on_answered(const ev_view *evview, const ev_head *head, const outcall_answered *event, ev_out *evout) {
    const instagram_calls *calls = instagram_read_calls(evview);
    const instagram_call_record *row;
    instagram_parse_work *work = parse_work_of(evout);
    instagram_check_target target_room; instagram_parse_input input;
    void *raw_scratch = work;
    (void)head;
    if (calls == NULL || event->go_seq == 0 || work == NULL) return;
    row = find_call(calls, event->go_seq);
    if (row == NULL) return;
    memset(&work->look, 0, sizeof work->look);
    input = (instagram_parse_input){.record = row, .event = event, .scratch = raw_scratch,
                                    .body = body_of(evview, event)};
    input.media_count = media_count_for(evview, row, work);
    input.is_moved = place_is_moved(evview, row, work);
    input.target = calls->target.has_target != 0 ? &calls->target
                                                 : fill_ig_check_target(evview, row, work, &target_room);
    instagram_on_answered_answer(evout, row, &input, work);
}

static void save_call_slot(instagram_call_record *slot, const ev_head *head, const outcall_go *event,
                           const channels_call_arg *arg) {
    memset(slot, 0, sizeof *slot);
    slot->go_seq = head->seq;
    slot->start_utc = ev_time_known(head) ? head->time_us / CORE_MICROS_PER_SECOND : 0;
    memcpy(slot->pub_id, arg->pub_id, CHANNELS_ID_BYTES);
    slot->call = event->call;
    slot->operation = event->operation;
    slot->channel = arg->channel;
    slot->step = arg->step <= CHANNELS_STEP_MAX ? arg->step : CHANNELS_STEP_SINGLE;
    slot->ref_bytes = arg->ref_bytes <= INSTAGRAM_CONTAINER_ID_MAX ? arg->ref_bytes : 0;
    if (slot->ref_bytes > 0) memcpy(slot->ref, arg->ref, slot->ref_bytes);
}

void instagram_calls_on_go(void *state, const ev_head *head, const outcall_go *event) {
    instagram_calls *calls = state;
    channels_call_arg arg;
    uint8_t idx = calls->next_slot;
    if (event->service != INSTAGRAM_SERVICE) return;
    if (idx >= INSTAGRAM_CALLS_MAX) idx = 0;
    memcpy(&arg, event->arg, sizeof arg);
    save_call_slot(&calls->rows[idx], head, event, &arg);
    calls->next_slot = posting_media_to_u8((idx + 1u) % INSTAGRAM_CALLS_MAX);
}

void instagram_calls_on_result(void *state, const ev_head *head, const outcall_result *event) {
    instagram_calls *calls = state;
    (void)head;
    for (size_t idx = 0; idx < INSTAGRAM_CALLS_MAX; idx++) {
        if (calls->rows[idx].go_seq == event->go_seq && event->go_seq != 0) {
            calls->rows[idx].answered = 1;
            return;
        }
    }
}

void instagram_calls_on_started(void *state, const ev_head *head, const ev_started *event) {
    instagram_calls *calls = state;
    (void)head;
    (void)event;
    memset(calls->rows, 0, sizeof calls->rows);
    calls->next_slot = 0;
}

static instagram_carousel_slot *carousel_slot_for(instagram_carousel_table *table,
                                                  const uint8_t pub_id[CHANNELS_ID_BYTES]) {
    for (uint8_t slot = 0; slot < INSTAGRAM_CAROUSEL_SLOTS; slot++) {
        if (table->slots[slot].used != 0 && memcmp(table->slots[slot].pub_id, pub_id, CHANNELS_ID_BYTES) == 0) {
            return &table->slots[slot];
        }
    }
    for (uint8_t slot = 0; slot < INSTAGRAM_CAROUSEL_SLOTS; slot++) {
        if (table->slots[slot].used == 0) return &table->slots[slot];
    }
    return &table->slots[table->next_slot % INSTAGRAM_CAROUSEL_SLOTS];
}

static instagram_carousel_slot *carousel_slot_ready(instagram_carousel_table *table,
                                                    const uint8_t pub_id[CHANNELS_ID_BYTES]) {
    instagram_carousel_slot *slot = carousel_slot_for(table, pub_id);
    if (slot->used != 0 && memcmp(slot->pub_id, pub_id, CHANNELS_ID_BYTES) == 0) return slot;
    memset(slot, 0, sizeof *slot);
    memcpy(slot->pub_id, pub_id, CHANNELS_ID_BYTES);
    slot->used = 1;
    table->next_slot = posting_media_to_u8((table->next_slot + 1u) % INSTAGRAM_CAROUSEL_SLOTS);
    return slot;
}

static bool carousel_tail_valid(const channels_carousel_item_ready *event, ev_bytes tail) {
    if (tail.bytes == NULL || tail.len != event->container_id_bytes) return false;
    return instagram_container_id_valid((core_str_t){(const char *)tail.bytes, tail.len},
                                        INSTAGRAM_CONTAINER_ID_MAX);
}

static bool carousel_event_valid(const channels_carousel_item_ready *event, ev_bytes tail) {
    if (event->channel < 1 || event->channel > CHANNELS_CHANNELS_MAX) return false;
    if (event->total < CHANNELS_CAROUSEL_MIN || event->total > CHANNELS_CAROUSEL_MAX) return false;
    if (event->slot < 1 || event->slot > event->total) return false;
    if (event->container_id_bytes < 1 || event->container_id_bytes > INSTAGRAM_CONTAINER_ID_MAX) return false;
    return carousel_tail_valid(event, tail);
}

static void store_carousel_item(instagram_carousel_table *table, const channels_carousel_item_ready *event,
                                ev_bytes tail) {
    instagram_carousel_slot *slot;
    uint8_t index;
    if (event == NULL || !carousel_event_valid(event, tail)) return;
    if (!nonzero_id(event->pub_id)) return;
    slot = carousel_slot_ready(table, event->pub_id);
    slot->total = event->total;
    index = event->slot - 1u;
    memset(slot->ids[index], 0, INSTAGRAM_CONTAINER_ID_MAX + 1);
    memcpy(slot->ids[index], tail.bytes, tail.len);
    slot->id_lens[index] = posting_media_to_u8(tail.len);
}

void instagram_calls_on_carousel_item_ready(void *state, const ev_head *head,
                                            const channels_carousel_item_ready *event, ev_bytes tail) {
    instagram_calls *calls = state;
    (void)head;
    if (calls == NULL) return;
    store_carousel_item(&calls->carousel, event, tail);
}
