#include "systems/posting/channels/facebook/facebook_request.h"

#include <string.h>

#include "systems/posting/channels/facebook/src/facebook_request_priv.h"

static const char method_get[] = "GET";
static const char method_post[] = "POST";
static const char method_delete[] = "DELETE";
static const char path_feed_suffix[] = "/feed";
static const char path_photos_suffix[] = "/photos";
static const char path_check_suffix[] = "/feed?fields=id,message,created_time&limit=10";

static core_str_t method_for(uint16_t operation) {
    if (operation == CHANNELS_OP_DELETE) return core_str_from_cstr(method_delete);
    if (operation == CHANNELS_OP_CHECK) return core_str_from_cstr(method_get);
    return core_str_from_cstr(method_post);
}

static core_str_t content_type_for(uint16_t operation) {
    if (operation == CHANNELS_OP_SEND || operation == CHANNELS_OP_EDIT) {
        return core_str_from_cstr(FACEBOOK_CONTENT_TYPE_FORM);
    }
    return (core_str_t){"", 0};
}

static cred_writer *open_writer(facebook_request_work *work, core_buf_t *sink, char *room, size_t cap) {
    memset(&work->writer, 0, sizeof work->writer);
    if (!core_buf_init(sink, room, cap)) return NULL;
    work->writer.out = sink;
    return &work->writer;
}

static bool writer_ok(const cred_writer *writer) {
    return !core_buf_overflow(writer->out) && writer->depth == 0;
}

static bool build_page_path(cred_writer *writer, const facebook_request_input *input, const char *suffix) {
    cred_put_literal(writer, core_str_from_cstr("/"));
    cred_put_literal(writer, core_str_from_cstr(FACEBOOK_GRAPH_VERSION));
    cred_put_literal(writer, core_str_from_cstr("/"));
    if (input->use_identity_template) {
        cred_put_name(writer, CRED_IDENTITY, core_str_from_cstr(FACEBOOK_IDENTITY_PAGE_ID));
    } else {
        cred_put_literal(writer, input->page_id);
    }
    cred_put_literal(writer, core_str_from_cstr(suffix));
    return writer_ok(writer);
}

static bool build_path_template(const facebook_request_input *input, facebook_request_work *work) {
    cred_writer *writer = open_writer(work, &work->path, work->path_room, sizeof work->path_room);
    if (writer == NULL) return false;
    if (input->operation == CHANNELS_OP_CHECK) return build_page_path(writer, input, path_check_suffix);
    if (input->operation == CHANNELS_OP_SEND) {
        return build_page_path(writer, input, input->is_photo ? path_photos_suffix : path_feed_suffix);
    }
    cred_put_literal(writer, core_str_from_cstr("/"));
    cred_put_literal(writer, core_str_from_cstr(FACEBOOK_GRAPH_VERSION));
    cred_put_literal(writer, core_str_from_cstr("/"));
    cred_put_literal(writer, input->post_id);
    return writer_ok(writer);
}

static bool build_auth_template(facebook_request_work *work) {
    cred_writer *writer = open_writer(work, &work->auth, work->auth_room, sizeof work->auth_room);
    if (writer == NULL) return false;
    cred_open(writer, CRED_GROUP, 0);
    cred_put_literal(writer, core_str_from_cstr("Bearer "));
    cred_put_name(writer, CRED_SECRET, core_str_from_cstr(FACEBOOK_SECRET_PAGE_TOKEN));
    cred_close(writer);
    return writer_ok(writer);
}

static bool append_form_field(core_buf_t *sink, const char *prefix, core_str_t value) {
    core_buf_put_str(sink, core_str_from_cstr(prefix));
    return facebook_request_encode_form_value(sink, value);
}

static facebook_build_reason build_photo_body(const facebook_request_input *input, core_buf_t *text) {
    if (!append_form_field(text, "url=", input->image_url)) return FACEBOOK_BUILD_BODY_TOO_LONG;
    if (input->message.len == 0) return FACEBOOK_BUILD_OK;
    return append_form_field(text, "&message=", input->message) ? FACEBOOK_BUILD_OK : FACEBOOK_BUILD_BODY_TOO_LONG;
}

static facebook_build_reason build_feed_body(const facebook_request_input *input, core_buf_t *text) {
    if (!append_form_field(text, "message=", input->message)) return FACEBOOK_BUILD_BODY_TOO_LONG;
    if (input->operation != CHANNELS_OP_SEND || input->link.len == 0) return FACEBOOK_BUILD_OK;
    return append_form_field(text, "&link=", input->link) ? FACEBOOK_BUILD_OK : FACEBOOK_BUILD_BODY_TOO_LONG;
}

static facebook_build_reason build_body_text(const facebook_request_input *input, facebook_request_work *work) {
    core_buf_t *text = &work->scratch;
    if (!core_buf_init(text, work->scratch_room, sizeof work->scratch_room)) return FACEBOOK_BUILD_TEMPLATE_ERR;
    if (input->operation == CHANNELS_OP_DELETE || input->operation == CHANNELS_OP_CHECK) return FACEBOOK_BUILD_OK;
    if (input->operation == CHANNELS_OP_SEND && input->is_photo) return build_photo_body(input, text);
    return build_feed_body(input, text);
}

static facebook_build_reason build_body_template(const facebook_request_input *input, facebook_request_work *work) {
    facebook_build_reason reason = build_body_text(input, work);
    cred_writer *writer;
    if (reason != FACEBOOK_BUILD_OK) return reason;
    writer = open_writer(work, &work->body, work->body_room, sizeof work->body_room);
    if (writer == NULL) return FACEBOOK_BUILD_TEMPLATE_ERR;
    if (core_buf_len(&work->scratch) > 0) cred_put_literal(writer, core_buf_str(&work->scratch));
    return writer_ok(writer) ? FACEBOOK_BUILD_OK : FACEBOOK_BUILD_BODY_TOO_LONG;
}

static void fill_refusal(uint64_t go_seq, facebook_build_reason reason, facebook_request_result *reply) {
    channels_done_arg done_arg;
    memset(&done_arg, 0, sizeof done_arg);
    done_arg.error_code = facebook_refuse_code(reason);
    done_arg.flags = CHANNELS_DONE_FLAG_NOT_SENT;
    memset(reply, 0, sizeof *reply);
    reply->reason = reason;
    reply->refusal.go_seq = go_seq;
    reply->refusal.outcome = OUTCALL_OUTCOME_REFUSED;
    memcpy(reply->refusal.done_arg, &done_arg, sizeof done_arg);
}

static uint16_t checked_u16(size_t value) {
    uint16_t capped = UINT16_MAX;
    if (value <= UINT16_MAX) memcpy(&capped, &value, sizeof capped);
    return capped;
}

static uint32_t checked_u32(size_t value) {
    uint32_t capped = UINT32_MAX;
    if (value <= UINT32_MAX) memcpy(&capped, &value, sizeof capped);
    return capped;
}

static void fill_fixed(const facebook_request_input *input, facebook_request_result *reply) {
    outcall_request *fixed = &reply->fixed;
    fixed->starts = input->starts;
    fixed->go_seq = input->go_seq;
    fixed->start_by_us = input->start_by_us;
    fixed->deadline_us = input->deadline_us;
    fixed->budget_ms = input->budget_ms <= OUTCALL_BUDGET_MAX_MS ? input->budget_ms : (uint32_t)OUTCALL_BUDGET_MAX_MS;
    fixed->answer_max = OUTCALL_ANSWER_MAX;
    fixed->method_bytes = checked_u16(reply->method.len);
    fixed->host_bytes = checked_u16(reply->host.len);
    fixed->path_bytes = checked_u16(reply->path_tpl.len);
    fixed->type_bytes = checked_u16(reply->content_type.len);
    fixed->auth_bytes = checked_u16(reply->auth_tpl.len);
    fixed->capture_bytes = 0u;
    fixed->body_bytes = checked_u32(reply->body_tpl.len);
    fixed->to_blob = 0u;
}

static void set_built_slices(const facebook_request_input *input, const facebook_request_work *work,
                             facebook_request_result *reply) {
    reply->built = true;
    reply->method = method_for(input->operation);
    reply->host = core_str_from_cstr(FACEBOOK_GRAPH_HOST);
    reply->path_tpl = core_buf_str(&work->path);
    reply->content_type = content_type_for(input->operation);
    reply->auth_tpl = core_buf_str(&work->auth);
    reply->body_tpl = core_buf_str(&work->body);
    fill_fixed(input, reply);
}

bool facebook_request_build(const facebook_request_input *input, const editorial_channel_desc *desc,
                            facebook_request_work *work, facebook_request_result *reply) {
    facebook_build_reason reason;
    if (input == NULL || work == NULL || reply == NULL) return false;
    memset(reply, 0, sizeof *reply);
    reason = facebook_request_validate_input(input, desc);
    if (reason != FACEBOOK_BUILD_OK) { fill_refusal(input->go_seq, reason, reply); return false; }
    if (!build_path_template(input, work) || !build_auth_template(work)) {
        fill_refusal(input->go_seq, FACEBOOK_BUILD_TEMPLATE_ERR, reply);
        return false;
    }
    reason = build_body_template(input, work);
    if (reason != FACEBOOK_BUILD_OK) { fill_refusal(input->go_seq, reason, reply); return false; }
    set_built_slices(input, work, reply);
    return true;
}

uint32_t facebook_request_tail_bytes(const facebook_request_result *built) {
    size_t total = built->method.len + built->host.len + built->path_tpl.len;
    total += built->content_type.len + built->auth_tpl.len + built->body_tpl.len;
    return checked_u32(total);
}

static unsigned char *copy_slice(unsigned char *dst, core_str_t slice) {
    if (slice.len > 0) memcpy(dst, slice.ptr, slice.len);
    return dst + slice.len;
}

void facebook_request_write_tail(const facebook_request_result *built, unsigned char *tail) {
    unsigned char *cursor = copy_slice(tail, built->method);
    cursor = copy_slice(cursor, built->host);
    cursor = copy_slice(cursor, built->path_tpl);
    cursor = copy_slice(cursor, built->content_type);
    cursor = copy_slice(cursor, built->auth_tpl);
    (void)copy_slice(cursor, built->body_tpl);
}
