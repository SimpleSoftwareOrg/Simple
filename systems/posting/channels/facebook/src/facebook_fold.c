#include "systems/posting/channels/facebook/src/facebook_glue.h"

#include <string.h>

#include "lib/base/core/units.h"

static bool is_facebook_op(uint16_t operation) {
    return operation == CHANNELS_OP_SEND || operation == CHANNELS_OP_EDIT || operation == CHANNELS_OP_DELETE ||
           operation == CHANNELS_OP_CHECK;
}

static facebook_book_entry *find_entry(facebook_book *book, uint64_t go_seq) {
    if (go_seq == 0) return NULL;
    for (uint32_t index = 0; index < FACEBOOK_BOOK_SLOTS; index++) {
        if (book->entries[index].go_seq == go_seq) return &book->entries[index];
    }
    return NULL;
}

static const facebook_book_entry *find_const_entry(const facebook_book *book, uint64_t go_seq) {
    if (go_seq == 0) return NULL;
    for (uint32_t index = 0; index < FACEBOOK_BOOK_SLOTS; index++) {
        if (book->entries[index].go_seq == go_seq) return &book->entries[index];
    }
    return NULL;
}

void facebook_book_on_outcall_go(facebook_book *book, const ev_head *head, const outcall_go *event) {
    uint32_t slot;
    facebook_book_entry *entry;
    channels_call_arg arg;
    if (event->service != FACEBOOK_SERVICE || !is_facebook_op(event->operation)) return;
    memcpy(&arg, event->arg, sizeof arg);
    slot = book->next_slot < FACEBOOK_BOOK_SLOTS ? book->next_slot : 0u;
    entry = &book->entries[slot];
    memset(entry, 0, sizeof *entry);
    entry->go_seq = head->seq;
    memcpy(entry->pub_id, arg.pub_id, CHANNELS_ID_BYTES);
    entry->call = event->call;
    entry->operation = event->operation;
    entry->channel = arg.channel;
    book->next_slot = (slot + 1u) % FACEBOOK_BOOK_SLOTS;
}

void facebook_book_on_outcall_answered(facebook_book *book, const ev_head *head, const outcall_answered *event) {
    facebook_book_entry *entry = find_entry(book, event->go_seq);
    (void)head;
    if (entry != NULL) entry->answered = 1u;
}

void facebook_book_on_outcall_done(facebook_book *book, const ev_head *head, const outcall_done *event) {
    (void)book;
    (void)head;
    (void)event;
}

void facebook_book_on_started(facebook_book *book, const ev_head *head, const ev_started *event) {
    (void)head;
    (void)event;
    memset(book, 0, sizeof *book);
}

static facebook_scratch *scratch_of(ev_out *out) {
    uint32_t bytes = 0;
    void *area = ev_scratch(out, &bytes);
    if (area == NULL || bytes < sizeof(facebook_scratch)) return NULL;
    return area;
}

static void refuse_go(ev_out *evout, uint64_t go_seq, uint32_t code) {
    outcall_result result;
    channels_done_arg done_arg;
    memset(&result, 0, sizeof result);
    memset(&done_arg, 0, sizeof done_arg);
    done_arg.error_code = code;
    done_arg.flags = CHANNELS_DONE_FLAG_NOT_SENT;
    result.go_seq = go_seq;
    result.outcome = OUTCALL_OUTCOME_REFUSED;
    memcpy(result.done_arg, &done_arg, sizeof done_arg);
    facebook_emit_result(evout, &result);
}

static bool content_matches(const posting_content_view *item, const channels_call_arg *arg) {
    if (arg->channel != 0 && item->channel != 0 && item->channel != arg->channel) return false;
    return memcmp(item->pub_id, arg->pub_id, CHANNELS_ID_BYTES) == 0 && item->revision == arg->revision;
}

static void apply_page_id(const posting_content_view *item, facebook_request_input *input) {
    core_str_t page = item != NULL ? posting_content_find_route_id(item, EDITORIAL_ROUTE_ID_PAGE)
                                   : (core_str_t){NULL, 0};
    if (page.len > 0) {
        input->page_id = page;
        input->use_identity_template = false;
    } else {
        input->use_identity_template = true;
    }
}

static void apply_post_id(const posting_content_view *item, const channels_call_arg *arg,
                          facebook_request_input *input) {
    uint8_t ref_len = arg->ref_bytes <= CHANNELS_CALL_REF_MAX ? arg->ref_bytes : 0u;
    if (ref_len > 0) {
        input->post_id = (core_str_t){arg->ref, ref_len};
    } else if (item != NULL && item->has_remote_id != 0) {
        input->post_id = item->remote_id;
    }
}

static uint32_t fill_send_content(const posting_content_view *item, const channels_call_arg *arg,
                                  facebook_request_input *input) {
    if (item == NULL || !content_matches(item, arg) || item->approved == 0) {
        return CHANNELS_REFUSE_CONTENT_MISSING;
    }
    input->message = item->text;
    if (item->image_count > 0) {
        const posting_content_image *img = &item->images[0];
        if (img->has_url == 0 || img->url_len == 0) return CHANNELS_REFUSE_CONTENT_MISSING;
        input->is_photo = true;
        input->image_url = (core_str_t){img->url, img->url_len};
    }
    return CHANNELS_REFUSE_NONE;
}

static uint32_t check_send_view(const posting_content_view *item, const channels_call_arg *arg) {
    if (item == NULL || !content_matches(item, arg) || item->approved == 0) {
        return CHANNELS_REFUSE_CONTENT_MISSING;
    }
    if (item->image_count > 1u) return CHANNELS_REFUSE_OVER_LIMIT;
    if (item->image_count == 1u && (item->images[0].has_url == 0 || item->images[0].url_len == 0)) {
        return CHANNELS_REFUSE_CONTENT_MISSING;
    }
    return CHANNELS_REFUSE_NONE;
}

static bool changes_elsewhere(const outcall_go *event, const posting_content_view *item) {
    if (event->operation != CHANNELS_OP_EDIT && event->operation != CHANNELS_OP_DELETE) return false;
    return item == NULL || item->message_moved != 0;
}

static uint32_t fill_go_input(const outcall_go *event, const channels_call_arg *arg,
                              const posting_content_view *item) {
    if (arg->step != CHANNELS_STEP_SINGLE) return CHANNELS_REFUSE_UNSUPPORTED_OP;
    if (event->operation == CHANNELS_OP_SEND) return check_send_view(item, arg);
    if (event->operation == CHANNELS_OP_EDIT &&
        (item == NULL || !content_matches(item, arg) || item->approved_edit == 0)) {
        return CHANNELS_REFUSE_CONTENT_MISSING;
    }
    return changes_elsewhere(event, item) ? CHANNELS_REFUSE_BAD_ROUTE : CHANNELS_REFUSE_NONE;
}

static void populate_request_input(const outcall_go *event, const channels_call_arg *arg,
                                   const posting_content_view *item, facebook_request_input *input) {
    memset(input, 0, sizeof *input);
    input->starts = event->starts;
    input->start_by_us = event->start_by_us;
    input->deadline_us = event->deadline_us;
    input->budget_ms = event->budget_ms;
    input->service = event->service;
    input->operation = event->operation;
    apply_page_id(item, input);
    apply_post_id(item, arg, input);
    if (event->operation == CHANNELS_OP_SEND) (void)fill_send_content(item, arg, input);
    if (event->operation == CHANNELS_OP_EDIT && item != NULL) input->message = item->text;
}

static void run_go_build(const ev_head *head, const outcall_go *event, facebook_scratch *scratch, ev_out *evout) {
    const posting_content_view *item = scratch->req_input.starts != 0 ? &scratch->view_room : NULL;
    const editorial_channel_desc *desc = (item != NULL && item->has_desc != 0) ? &item->desc : NULL;
    uint32_t err = fill_go_input(event, &scratch->call_arg, item);
    unsigned char *tail;
    if (err != CHANNELS_REFUSE_NONE) { refuse_go(evout, head->seq, err); return; }
    populate_request_input(event, &scratch->call_arg, item, &scratch->req_input);
    scratch->req_input.go_seq = head->seq;
    if (!facebook_request_build(&scratch->req_input, desc, &scratch->request, &scratch->req_built)) {
        facebook_emit_result(evout, &scratch->req_built.refusal);
        return;
    }
    tail = facebook_emit_request(evout, &scratch->req_built.fixed, facebook_request_tail_bytes(&scratch->req_built));
    if (tail == NULL) return;
    facebook_request_write_tail(&scratch->req_built, tail);
    ev_commit(evout);
}

void facebook_on_outcall_go(const ev_view *evview, const ev_head *head, const outcall_go *event, ev_out *evout) {
    facebook_scratch *scratch = scratch_of(evout);
    if (event->service != FACEBOOK_SERVICE) return;
    if (scratch == NULL) { refuse_go(evout, head->seq, CHANNELS_REFUSE_OVER_LIMIT); return; }
    memcpy(&scratch->call_arg, event->arg, sizeof scratch->call_arg);
    scratch->req_input.starts = 0u;
    const posting_content_call call = {.pub_id = scratch->call_arg.pub_id, .time_us = head->time_us,
                                       .operation = event->operation};
    if (posting_content_lookup_to_call(facebook_read_content(evview), &call, &scratch->view_room)) {
        scratch->req_input.starts = 1u;
    }
    run_go_build(head, event, scratch, evout);
}

static core_str_t answer_body_of(const ev_view *view, const outcall_answered *event) {
    uint32_t bytes = 0;
    const unsigned char *ptr;
    if (event->in_blob != 0) {
        ptr = ev_view_blob(view, event->blob_hash, &bytes);
        return ptr == NULL ? (core_str_t){NULL, 0} : (core_str_t){(const char *)ptr, bytes};
    }
    if (event->body_bytes == 0) return (core_str_t){"", 0};
    ptr = ev_view_tail(view, &bytes);
    if (ptr == NULL || event->body_bytes > bytes) return (core_str_t){NULL, 0};
    return (core_str_t){(const char *)ptr, event->body_bytes};
}

static void fill_parse_input(const ev_view *view, const facebook_book_entry *entry,
                             const outcall_answered *event, facebook_parse_input *input) {
    memset(input, 0, sizeof *input);
    input->go_seq = event->go_seq;
    input->call_start_us = -1;
    input->retry_after_s = event->retry_after_s;
    input->operation = entry->operation;
    input->http_status = event->status;
    input->driver_outcome = event->outcome;
    input->exchanged = event->exchanged;
    input->is_photo = entry->is_photo != 0;
    input->prefix_bytes = entry->prefix_bytes;
    memcpy(input->prefix, entry->prefix, sizeof input->prefix);
    input->body = answer_body_of(view, event);
}

static void emit_fb_refusal(ev_out *evout, const facebook_book_entry *entry, facebook_scratch *scratch) {
    channels_refusal_text ref = {.go_seq = scratch->parsed.result.go_seq, .call = entry->call,
                                 .http_status = scratch->parsed.result.http_status, .channel = entry->channel};
    uint8_t safe_len;
    unsigned char *tail;
    if (scratch->parsed.result.outcome != OUTCALL_OUTCOME_REFUSED || scratch->parsed.error_message_bytes == 0) {
        return;
    }
    safe_len = channels_sanitize_refusal(scratch->parsed.error_message, scratch->parsed.error_message_bytes,
                                         scratch->safe_refusal);
    if (safe_len == 0) return;
    memcpy(ref.pub_id, entry->pub_id, CHANNELS_ID_BYTES);
    ref.text_bytes = safe_len;
    tail = facebook_emit_refusal(evout, &ref, safe_len);
    if (tail == NULL) return;
    memcpy(tail, scratch->safe_refusal, safe_len);
    ev_commit(evout);
}

static void fill_send_photo_fallback(const ev_view *evview, const facebook_book_entry *entry,
                                     facebook_scratch *scratch, facebook_parse_input *input) {
    if (entry->operation != CHANNELS_OP_SEND || input->is_photo) return;
    if (!posting_content_lookup(facebook_read_content(evview), entry->pub_id, &scratch->view_room)) return;
    input->is_photo = scratch->view_room.image_count == 1u;
}

static void fill_check_expect(const ev_view *evview, const facebook_book_entry *entry, facebook_scratch *scratch,
                              facebook_parse_input *input) {
    int64_t from_utc = chan_sends_from(facebook_read_sends(evview), entry->pub_id);
    size_t copy_len;
    if (entry->operation != CHANNELS_OP_CHECK || input->prefix_bytes != 0) return;
    if (!posting_content_lookup(facebook_read_content(evview), entry->pub_id, &scratch->view_room)) return;
    if (from_utc > 0) input->call_start_us = from_utc * CORE_MICROS_PER_SECOND;
    input->look = (chan_whose_look){.content = facebook_read_content(evview), .pub_id = entry->pub_id};
    input->by_name = scratch->view_room.has_remote_id != 0;
    copy_len = scratch->view_room.text.len;
    if (copy_len > FACEBOOK_CHECK_PREFIX_BYTES) copy_len = FACEBOOK_CHECK_PREFIX_BYTES;
    if (copy_len == 0 || scratch->view_room.text.ptr == NULL) return;
    memcpy(input->prefix, scratch->view_room.text.ptr, copy_len);
    input->prefix_bytes = copy_len & UINT8_MAX;
}

static void fill_asked_page(const ev_view *evview, const facebook_book_entry *entry, facebook_scratch *scratch,
                            facebook_parse_input *input) {
    const posting_content_state *content = facebook_read_content(evview);
    if (!posting_content_lookup(content, entry->pub_id, &scratch->view_room)) return;
    input->is_moved = !posting_content_place_held(content, entry->pub_id);
    if (!input->is_moved) input->page = posting_content_find_route_id(&scratch->view_room, EDITORIAL_ROUTE_ID_PAGE);
}

void facebook_on_outcall_answered(const ev_view *evview, const ev_head *head, const outcall_answered *event,
                                  ev_out *evout) {
    const facebook_book *book = facebook_read_book(evview);
    const facebook_book_entry *entry;
    facebook_scratch *scratch = scratch_of(evout);
    facebook_parse_input input;
    (void)head;
    if (book == NULL || scratch == NULL) return;
    entry = find_const_entry(book, event->go_seq);
    if (entry == NULL || entry->answered != 0) return;
    fill_parse_input(evview, entry, event, &input);
    fill_send_photo_fallback(evview, entry, scratch, &input);
    fill_check_expect(evview, entry, scratch, &input);
    fill_asked_page(evview, entry, scratch, &input);
    facebook_parse_answer(&input, &scratch->parse, &scratch->parsed);
    emit_fb_refusal(evout, entry, scratch);
    facebook_emit_result(evout, &scratch->parsed.result);
}
