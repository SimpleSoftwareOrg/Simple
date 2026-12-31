#include <stddef.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "systems/posting/channels/gbp/src/gbp_glue.h"
#include "systems/posting/channels/gbp/src/gbp_request_part.h"

static void refuse_go(ev_out *evout, const ev_head *head, uint32_t code) {
    outcall_result result; channels_done_arg done;
    memset(&result, 0, sizeof result); memset(&done, 0, sizeof done);
    done.flags = CHANNELS_DONE_FLAG_NOT_SENT; done.error_code = code;
    result.go_seq = head->seq; result.outcome = OUTCALL_OUTCOME_REFUSED;
    memcpy(result.done_arg, &done, sizeof done); gbp_emit_result(evout, &result);
}

static core_str_t post_ref_of(const outcall_go *event, const posting_content_view *item) {
    uint8_t ref_bytes = event->arg[offsetof(channels_call_arg, ref_bytes)]; const unsigned char *ref_ptr = event->arg + offsetof(channels_call_arg, ref);
    if (ref_bytes > 0 && ref_bytes <= CHANNELS_CALL_REF_MAX) {
        core_str_t ref = {(const char *)ref_ptr, ref_bytes};
        bool cut = item != NULL && item->has_remote_id != 0 && core_str_starts_with(item->remote_id, ref);
        return cut ? item->remote_id : ref;
    }
    if (item != NULL && item->has_remote_id != 0) return item->remote_id; return (core_str_t){NULL, 0};
}

static bool usable_place_id(core_str_t value) {
    return value.len == 0 || (value.len <= POSTING_CONTENT_ROUTE_ID_BYTES && gbp_valid_place_id(value));
}

static bool save_route_ids(gbp_request_work *work, const posting_content_view *item) {
    core_str_t acct; core_str_t loc;
    if (item == NULL) return true; acct = posting_content_find_route_id(item, EDITORIAL_ROUTE_ID_ACCOUNT);
    loc = posting_content_find_route_id(item, EDITORIAL_ROUTE_ID_LOCATION);
    if (!usable_place_id(acct) || !usable_place_id(loc)) return false;
    if (acct.len > 0) {
        memcpy(work->account_id, acct.ptr, acct.len);
        work->account_len = core_at_most_u8(acct.len, POSTING_CONTENT_ROUTE_ID_BYTES);
    }
    if (loc.len > 0) {
        memcpy(work->location_id, loc.ptr, loc.len);
        work->location_len = core_at_most_u8(loc.len, POSTING_CONTENT_ROUTE_ID_BYTES);
    }
    return true;
}

static bool is_elsewhere(const gbp_request_work *work, core_str_t remote_name) {
    core_str_t ours = {work->location_id, work->location_len};
    return remote_name.len > 0 && ours.len > 0 && !core_str_eq(gbp_post_location(remote_name), ours);
}

static void fill_gbp_media(const posting_content_view *item, uint16_t operation, gbp_post_input *input) {
    if (operation == CHANNELS_OP_EDIT) return;
    input->media_count = item->image_count;
    if (item->image_count > 0 && item->images[0].has_url != 0) {
        input->media_url = (core_str_t){item->images[0].url, item->images[0].url_len};
    }
}

static void fill_gbp_time(const posting_content_view *item, gbp_post_input *input) {
    input->start_utc = item->event_start_utc; input->end_utc = item->event_end_utc;
    input->start_offset_s = item->start_offset_s; input->end_offset_s = item->end_offset_s;
    input->has_local_time = 1u;
}

static bool gbp_may_go(const posting_content_view *item, uint16_t operation) {
    if (item == NULL) return false;
    return operation == CHANNELS_OP_EDIT ? item->approved_edit != 0 : item->approved != 0;
}

static bool fill_gbp_post(const outcall_go *event, const posting_content_view *item, gbp_post_input *input) {
    channels_call_arg arg; memcpy(&arg, event->arg, sizeof arg);
    memset(input, 0, sizeof *input); if (!gbp_may_go(item, event->operation) || item->revision != arg.revision) return false;
    if (memcmp(item->pub_id, arg.pub_id, CHANNELS_ID_BYTES) != 0) return false; if (item->has_event_time == 0 || item->has_offsets == 0) return false;
    input->lang = (core_str_t){item->lang, EDITORIAL_LANG_BYTES}; input->summary = item->text;
    input->title = item->event_title; input->post_id_ref = post_ref_of(event, item);
    if (gbp_valid_post_name(input->post_id_ref)) input->remote_name = input->post_id_ref;
    fill_gbp_media(item, event->operation, input);
    fill_gbp_time(item, input);
    return true;
}

static gbp_req_reason build_post_body(gbp_request_work *work, const outcall_go *event,
                                      const posting_content_view *item, core_str_t *post_ref) {
    gbp_post_input input; gbp_req_reason reason;
    if (!fill_gbp_post(event, item, &input)) return GBP_REQ_NO_LOCAL_TIME;
    reason = gbp_req_add_button(&work->button, item, &input);
    if (reason != GBP_REQ_OK) return reason;
    work->has_cta = input.cta_url.len > 0 ? 1u : 0u;
    reason = gbp_request_check_post(&input, event->operation == CHANNELS_OP_EDIT);
    if (reason != GBP_REQ_OK) return reason; reason = gbp_req_check_times(&input, &work->start_local, &work->end_local);
    if (reason != GBP_REQ_OK) return reason; if (!core_buf_init(&work->text, work->text_room, sizeof work->text_room)) return GBP_REQ_TOO_LARGE;
    *post_ref = input.post_id_ref;
    return gbp_req_write_post_json(&input, &work->start_local, &work->end_local, &work->text);
}

static bool is_named_check(const outcall_go *event) {
    return event->operation == CHANNELS_OP_CHECK && event->arg[offsetof(channels_call_arg, ref_bytes)] > 0;
}

static gbp_req_reason build_path(gbp_request_work *work, core_str_t remote_name, core_str_t post_ref) {
    if (work->operation != CHANNELS_OP_CHECK && is_elsewhere(work, remote_name)) return GBP_REQ_BAD_NAME;
    return gbp_req_path_template(work, remote_name, post_ref) ? GBP_REQ_OK : GBP_REQ_TOO_LARGE;
}

static gbp_req_reason build_op_body(gbp_request_work *work, const outcall_go *event,
                                    const posting_content_view *item, core_str_t *remote_name) {
    core_str_t post_ref = {NULL, 0}; gbp_req_reason reason;
    if (event->operation == CHANNELS_OP_SEND || event->operation == CHANNELS_OP_EDIT) {
        reason = build_post_body(work, event, item, &post_ref); if (reason != GBP_REQ_OK) return reason;
        if (gbp_valid_post_name(post_ref)) { *remote_name = post_ref; post_ref = (core_str_t){NULL, 0}; }
    } else if (event->operation == CHANNELS_OP_DELETE || is_named_check(event)) {
        post_ref = post_ref_of(event, item);
        if (gbp_valid_post_name(post_ref)) {
            *remote_name = post_ref;
            post_ref = (core_str_t){NULL, 0};
        } else if (!gbp_req_safe_ref(post_ref)) {
            return GBP_REQ_BAD_NAME;
        }
    }
    return build_path(work, *remote_name, post_ref);
}

static gbp_req_reason check_place(const outcall_go *event, const posting_content_view *item) {
    if (event->operation != CHANNELS_OP_EDIT && event->operation != CHANNELS_OP_DELETE) return GBP_REQ_OK;
    return item == NULL || item->message_moved != 0 ? GBP_REQ_BAD_NAME : GBP_REQ_OK;
}

static gbp_req_reason build_templates(gbp_request_work *work, const outcall_go *event,
                                      const posting_content_view *item, int64_t now_us) {
    core_str_t remote_name = {NULL, 0}; gbp_req_reason reason = gbp_req_check_go(event);
    if (reason == GBP_REQ_OK) reason = gbp_req_check_ended(event, item, now_us);
    if (reason == GBP_REQ_OK) reason = check_place(event, item);
    if (reason != GBP_REQ_OK) return reason; memset(work, 0, sizeof *work);
    work->operation = event->operation;
    if (!save_route_ids(work, item)) return GBP_REQ_BAD_NAME;
    reason = build_op_body(work, event, item, &remote_name); if (reason != GBP_REQ_OK) return reason;
    if (!gbp_req_auth_template(work) || !gbp_req_capture_template(work)) return GBP_REQ_TOO_LARGE;
    return gbp_req_body_template(work, event->operation == CHANNELS_OP_TOKEN_REFRESH) ? GBP_REQ_OK
                                                                                       : GBP_REQ_TOO_LARGE;
}

static gbp_request_work *work_of(ev_out *evout, void **view_room) {
    uint32_t bytes = 0; unsigned char *area = ev_scratch(evout, &bytes);
    if (area == NULL || bytes < sizeof(gbp_request_work) + sizeof(posting_content_view)) return NULL;
    *view_room = area + sizeof(gbp_request_work);
    void *raw = area; return raw;
}

static void emit_go_request(ev_out *evout, const gbp_request_work *work, const outcall_go *event, uint64_t seq) {
    outcall_request fixed; unsigned char *tail;
    gbp_req_fixed_of(work, event, seq, &fixed); tail = gbp_emit_request(evout, &fixed, gbp_req_tail_bytes(work));
    if (tail == NULL) return; gbp_req_tail_of(work, tail);
    ev_commit(evout);
}

void gbp_on_outcall_go(const ev_view *evview, const ev_head *head, const outcall_go *event, ev_out *evout) {
    void *view_room = NULL; gbp_request_work *work;
    channels_call_arg arg; const posting_content_view *item = NULL;
    gbp_req_reason reason; if (event->service != GBP_SERVICE) return;
    work = work_of(evout, &view_room);
    if (work == NULL) { refuse_go(evout, head, CHANNELS_REFUSE_OVER_LIMIT); return; }
    memcpy(&arg, event->arg, sizeof arg); const posting_content_call call = {.pub_id = arg.pub_id, .time_us = head->time_us, .operation = event->operation};
    if (posting_content_lookup_to_call(gbp_read_content(evview), &call, view_room)) item = view_room;
    reason = build_templates(work, event, item, head->time_us);
    if (reason != GBP_REQ_OK) { refuse_go(evout, head, gbp_refuse_code(reason)); return; }
    emit_go_request(evout, work, event, head->seq);
}
