#include "systems/posting/channels/facebook/src/facebook_glue.h"

#include <string.h>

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
    if (event->service != FACEBOOK_SERVICE || !is_facebook_op(event->operation)) return;
    slot = book->next_slot < FACEBOOK_BOOK_SLOTS ? book->next_slot : 0u;
    entry = &book->entries[slot];
    memset(entry, 0, sizeof *entry);
    entry->go_seq = head->seq;
    entry->call_start_us = head->time_us;
    entry->operation = event->operation;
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

static void refuse_go(ev_out *out, uint64_t go_seq, facebook_build_reason reason) {
    outcall_result result;
    channels_done_arg done_arg;
    memset(&result, 0, sizeof result);
    memset(&done_arg, 0, sizeof done_arg);
    done_arg.error_code = (uint32_t)reason;
    done_arg.flags = CHANNELS_DONE_FLAG_NOT_SENT;
    result.go_seq = go_seq;
    result.outcome = OUTCALL_OUTCOME_REFUSED;
    memcpy(result.done_arg, &done_arg, sizeof done_arg);
    (void)facebook_emit_result(out, &result);
}

static void fill_go_input(const ev_head *head, const outcall_go *event, const channels_call_arg *arg,
                          facebook_request_input *input) {
    uint8_t ref_len = arg->ref_bytes <= CHANNELS_CALL_REF_MAX ? arg->ref_bytes : 0u;
    memset(input, 0, sizeof *input);
    input->starts = event->starts;
    input->go_seq = head->seq;
    input->start_by_us = event->start_by_us;
    input->deadline_us = event->deadline_us;
    input->budget_ms = event->budget_ms;
    input->service = event->service;
    input->operation = event->operation;
    input->use_identity_template = true;
    input->post_id = (core_str_t){arg->ref, ref_len};
}

static void emit_built_request(const facebook_request_result *built, ev_out *out) {
    unsigned char *tail = facebook_emit_request(out, &built->fixed, facebook_request_tail_bytes(built));
    if (tail == NULL) return;
    facebook_request_write_tail(built, tail);
    ev_commit(out);
}

void facebook_on_outcall_go(const ev_view *view, const ev_head *head, const outcall_go *event, ev_out *out) {
    facebook_scratch *scratch = scratch_of(out);
    channels_call_arg arg;
    facebook_request_input input;
    facebook_request_result built;
    (void)view;
    if (event->service != FACEBOOK_SERVICE) return;
    if (scratch == NULL) { refuse_go(out, head->seq, FACEBOOK_BUILD_TEMPLATE_ERR); return; }
    if (event->operation == CHANNELS_OP_SEND) { refuse_go(out, head->seq, FACEBOOK_BUILD_NO_TEXT_IN_GO); return; }
    memcpy(&arg, event->arg, sizeof arg);
    fill_go_input(head, event, &arg, &input);
    if (!facebook_request_build(&input, NULL, &scratch->request, &built)) {
        (void)facebook_emit_result(out, &built.refusal);
        return;
    }
    emit_built_request(&built, out);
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
    input->call_start_us = entry->call_start_us;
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

void facebook_on_outcall_answered(const ev_view *view, const ev_head *head, const outcall_answered *event, ev_out *out) {
    const facebook_book *book = facebook_read_book(view);
    const facebook_book_entry *entry;
    facebook_scratch *scratch = scratch_of(out);
    facebook_parse_input input;
    (void)head;
    if (book == NULL || scratch == NULL) return;
    entry = find_const_entry(book, event->go_seq);
    if (entry == NULL || entry->answered != 0) return;
    fill_parse_input(view, entry, event, &input);
    facebook_parse_answer(&input, &scratch->parse, &scratch->parsed);
    (void)facebook_emit_result(out, &scratch->parsed.result);
}
