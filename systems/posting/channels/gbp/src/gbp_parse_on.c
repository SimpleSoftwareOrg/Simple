#include <string.h>

#include "systems/posting/channels/gbp/src/gbp_glue.h"
#include "systems/posting/channels/gbp/src/gbp_parse_part.h"

void gbp_parse_answer(const gbp_parse_input *input, gbp_parse_scratch *scratch, gbp_parsed *parsed) {
    void *raw; gbp_parse_work *work;
    if (parsed == NULL) return; memset(parsed, 0, sizeof *parsed);
    if (input == NULL || scratch == NULL) {
        parsed->result.outcome = OUTCALL_OUTCOME_BAD_ANSWER; return;
    }
    raw = scratch->bytes; work = raw;
    memset(work, 0, sizeof *work);
    if (input->answered.outcome != GBP_DRIVER_ANSWERED) {
        gbp_verdict_driver(input, parsed);
    } else if (input->operation == CHANNELS_OP_TOKEN_REFRESH) {
        gbp_verdict_refresh(input, parsed);
    } else {
        gbp_verdict_http(work, input, parsed);
        gbp_place_check(input, parsed);
    }
}

static bool answer_body_of(const ev_view *view, const outcall_answered *event, core_str_t *out) {
    uint32_t bytes = 0; const unsigned char *ptr;
    if (event->in_blob != 0) {
        ptr = ev_view_blob(view, event->blob_hash, &bytes); if (ptr == NULL) return false;
        *out = (core_str_t){(const char *)ptr, bytes};
        return true;
    }
    if (event->body_bytes == 0) {
        *out = (core_str_t){"", 0};
        return true;
    }
    ptr = ev_view_tail(view, &bytes); if (ptr == NULL || event->body_bytes > bytes) return false;
    *out = (core_str_t){(const char *)ptr, event->body_bytes};
    return true;
}

static gbp_parse_work *work_of(ev_out *out, posting_content_view **view_room) {
    uint32_t bytes = 0; void *base = ev_scratch(out, &bytes);
    unsigned char *area = base; if (base == NULL || bytes < sizeof(gbp_parse_work) + sizeof(posting_content_view)) return NULL;
    *view_room = (void *)(area + sizeof(gbp_parse_work));
    return base;
}

static bool event_is_known(const posting_content_view *item) {
    if (item->sent_start_utc == 0 || item->event_title.len == 0 || item->event_title.ptr == NULL) return false;
    return item->has_event_time != 0 && item->has_offsets != 0;
}

static void expect_own_post(const posting_content_view *item, gbp_parse_input *input) {
    input->expect.own_id = item->remote_id;
    input->is_live = item->pub_state == EDITORIAL_PUB_LIVE_STATE ? 1u : 0u;
    input->has_expect = 1u;
}

static const uint8_t *sent_title_of(const posting_content_state *content, const uint8_t pub_id[CHANNELS_ID_BYTES]) {
    uint32_t slot = posting_book_find_pub(content->pubs, pub_id);
    if (slot >= POSTING_BOOK_PUBS || (content->pubs[slot].sent.known & POSTING_BOOK_SENT_TITLE) == 0) return NULL;
    return content->pubs[slot].sent.title_hash;
}

static void fill_gbp_check_expect(const ev_view *evview, const gbp_parse_book *book,
                                  posting_content_view *item, gbp_parse_input *input) {
    int64_t from_utc = chan_sends_from(gbp_read_sends(evview), book->pub_id);
    if (book->operation != CHANNELS_OP_CHECK || book->by_name != 0) return;
    if (!posting_content_lookup(gbp_read_content(evview), book->pub_id, item)) return;
    if (item->has_remote_id != 0) {
        expect_own_post(item, input);
        return;
    }
    if (from_utc == 0 || !event_is_known(item)) return;
    if (!gbp_utc_to_civil(item->sent_start_utc, item->sent_offset_s, &input->expect.start_local)) return;
    input->is_live = item->pub_state == EDITORIAL_PUB_LIVE_STATE ? 1u : 0u;
    input->expect.title = item->event_title;
    input->expect.title_hash = sent_title_of(gbp_read_content(evview), book->pub_id);
    input->expect.call_start_utc = from_utc;
    input->expect.look = (chan_whose_look){.content = gbp_read_content(evview), .pub_id = book->pub_id};
    input->expect.has_start = 1u;
    input->expect.is_changed = item->approved_edit == 0 ? 1u : 0u;
    input->has_expect = 1u;
}

static void fill_gbp_asked(const ev_view *evview, const gbp_parse_book *book, posting_content_view *item, gbp_asked *asked) {
    const posting_content_state *content = gbp_read_content(evview);
    if (!posting_content_lookup(content, book->pub_id, item)) return;
    asked->is_moved = posting_content_place_held(content, book->pub_id) ? 0u : 1u;
    if (item->has_remote_id != 0) asked->number = item->remote_id;
    if (asked->is_moved == 0) asked->location = posting_content_find_route_id(item, EDITORIAL_ROUTE_ID_LOCATION);
}

static void decide_answered(const ev_view *view, gbp_parse_work *work, gbp_parse_input *input) {
    if (input->answered.outcome != GBP_DRIVER_ANSWERED) {
        gbp_verdict_driver(input, &work->detail);
    } else if (input->operation == CHANNELS_OP_TOKEN_REFRESH) {
        gbp_verdict_refresh(input, &work->detail);
    } else if (!answer_body_of(view, &input->answered, &input->body)) {
        gbp_verdict_init_result(input, OUTCALL_OUTCOME_BAD_ANSWER, 1, &work->detail);
    } else {
        gbp_verdict_http(work, input, &work->detail);
        gbp_place_check(input, &work->detail);
    }
}

static bool has_refusal_words(const gbp_parsed *detail) {
    channels_done_arg done;
    memcpy(&done, detail->result.done_arg, sizeof done);
    if (detail->message_bytes == 0) return false;
    return detail->result.outcome == OUTCALL_OUTCOME_REFUSED || done.check_verdict == CHANNELS_CHECK_REJECTED_AFTER;
}

static void emit_gbp_refusal(ev_out *evout, const gbp_parse_book *book, const gbp_parsed *detail) {
    channels_refusal_text ref = {.go_seq = detail->result.go_seq, .call = book->call,
                                 .http_status = detail->result.http_status, .channel = book->channel};
    char safe[CHANNELS_REFUSAL_TEXT_MAX]; uint8_t safe_len;
    unsigned char *tail; if (!has_refusal_words(detail)) return;
    safe_len = channels_sanitize_refusal(detail->message, detail->message_bytes, safe); if (safe_len == 0) return;
    memcpy(ref.pub_id, book->pub_id, CHANNELS_ID_BYTES); ref.text_bytes = safe_len;
    tail = gbp_emit_refusal(evout, &ref, safe_len); if (tail == NULL) return;
    memcpy(tail, safe, safe_len); ev_commit(evout);
}

static void emit_gbp_address(ev_out *evout, const gbp_parse_book *book, const gbp_parsed *detail) {
    channels_address address; uint16_t url_bytes = 0; unsigned char *tail; if (detail->result.outcome != OUTCALL_OUTCOME_OK) return;
    if (detail->search_url_bytes == 0 || detail->search_url_bytes > CHANNELS_ADDRESS_MAX) return;
    if (!channels_address_valid(detail->search_url, detail->search_url_bytes)) return;
    memset(&address, 0, sizeof address); memcpy(address.pub_id, book->pub_id, CHANNELS_ID_BYTES);
    memcpy(&url_bytes, &detail->search_url_bytes, sizeof url_bytes); address.url_bytes = url_bytes; address.channel = book->channel;
    tail = gbp_emit_address(evout, &address, detail->search_url_bytes); if (tail == NULL) return;
    memcpy(tail, detail->search_url, detail->search_url_bytes); ev_commit(evout);
}

static void emit_gbp_answer(ev_out *evout, const gbp_parse_book *book, const gbp_parsed *detail) {
    emit_gbp_refusal(evout, book, detail);
    emit_gbp_address(evout, book, detail);
    (void)gbp_emit_result(evout, &detail->result);
}

void gbp_on_outcall_answered(const ev_view *evview, const ev_head *head, const outcall_answered *event, ev_out *evout) {
    const gbp_parse_state *state = gbp_read_calls(evview); const gbp_parse_book *book = gbp_find_call(state, event->go_seq);
    posting_content_view *view_room = NULL; gbp_parse_work *work = work_of(evout, &view_room);
    gbp_parse_input input; gbp_asked asked = {0}; (void)head;
    if (book == NULL || book->answered != 0 || work == NULL) return; memset(&input, 0, sizeof input);
    input.answered = *event; input.operation = book->operation;
    input.by_name = book->by_name; input.is_live = book->by_name;
    fill_gbp_check_expect(evview, book, view_room, &input); memset(work, 0, sizeof *work);
    fill_gbp_asked(evview, book, view_room, &asked); input.asked = &asked;
    decide_answered(evview, work, &input); emit_gbp_answer(evout, book, &work->detail);
}
