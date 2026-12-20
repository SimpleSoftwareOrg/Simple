#include <string.h>

#include "systems/posting/channels/instagram/src/instagram_part.h"

static const char method_get[] = "GET";
static const char method_post[] = "POST";
static const char type_form[] = "application/x-www-form-urlencoded";
static const char path_media_suffix[] = "/media";
static const char path_publish_suffix[] = "/media_publish";
static const char path_status_suffix[] = "?fields=status_code";
static const char path_list_suffix[] = "/media?fields=id,caption,timestamp,permalink&limit=10";

static core_str_t method_of(uint16_t operation) {
    bool is_get = operation == CHANNELS_OP_CHECK;
    return core_str_from_cstr(is_get ? method_get : method_post);
}

static core_str_t type_of(uint16_t operation) {
    bool is_get = operation == CHANNELS_OP_CHECK;
    return core_str_from_cstr(is_get ? "" : type_form);
}

static channels_call_arg call_arg_of(const outcall_go *event) {
    channels_call_arg arg;
    memcpy(&arg, event->arg, sizeof arg);
    return arg;
}

static bool valid_send_image(const posting_content_view *content, instagram_refuse_reason *reason) {
    core_str_t image_url;
    if (content->image_count == 0 || content->images[0].has_url == 0 || content->images[0].url_len == 0) {
        *reason = INSTAGRAM_REFUSE_NO_IMAGE;
        return false;
    }
    if (content->images[0].url_len > INSTAGRAM_IMAGE_URL_MAX) {
        *reason = INSTAGRAM_REFUSE_BAD_IMAGE_URL;
        return false;
    }
    image_url = (core_str_t){.ptr = content->images[0].url, .len = content->images[0].url_len};
    if (!instagram_https_url_valid(image_url)) { *reason = INSTAGRAM_REFUSE_BAD_IMAGE_URL; return false; }
    return true;
}

static bool valid_send_caption(const posting_content_view *content, instagram_refuse_reason *reason) {
    instagram_limits limits;
    instagram_refuse_reason caption_err;
    if (content->text.len > INSTAGRAM_CAPTION_BYTES_MAX) {
        *reason = INSTAGRAM_REFUSE_CAPTION_TOO_LONG;
        return false;
    }
    limits = instagram_limits_from_desc(content->has_desc != 0 ? &content->desc : NULL);
    caption_err = instagram_check_caption(content->text, &limits);
    if (caption_err != INSTAGRAM_REFUSE_NONE) { *reason = caption_err; return false; }
    return true;
}

static bool content_matches_arg(const posting_content_view *content, const channels_call_arg *arg) {
    if (arg->channel != 0 && content->channel != 0 && content->channel != arg->channel) return false;
    if (memcmp(content->pub_id, arg->pub_id, CHANNELS_ID_BYTES) != 0) return false;
    return content->revision == arg->revision && content->approved != 0;
}

static bool valid_send_plan(const posting_content_view *content, const channels_call_arg *arg,
                            instagram_refuse_reason *reason) {
    if (arg->step > CHANNELS_STEP_CONTAINER) { *reason = INSTAGRAM_REFUSE_BAD_CONTENT; return false; }
    if (content == NULL || !content_matches_arg(content, arg)) {
        *reason = INSTAGRAM_REFUSE_BAD_CONTENT;
        return false;
    }
    if (!valid_send_image(content, reason)) return false;
    return valid_send_caption(content, reason);
}

static bool valid_ref_plan(const channels_call_arg *arg, instagram_refuse_reason *reason) {
    core_str_t ref = {.ptr = arg->ref, .len = arg->ref_bytes};
    if (!instagram_container_id_valid(ref, INSTAGRAM_CONTAINER_ID_MAX)) {
        *reason = INSTAGRAM_REFUSE_BAD_CONTAINER_ID;
        return false;
    }
    return true;
}

bool instagram_req_plan_valid(const posting_content_view *content, const outcall_go *event,
                              instagram_refuse_reason *reason) {
    channels_call_arg arg;
    *reason = INSTAGRAM_REFUSE_NONE;
    if (event == NULL || event->service != INSTAGRAM_SERVICE) {
        *reason = INSTAGRAM_REFUSE_BAD_SERVICE;
        return false;
    }
    arg = call_arg_of(event);
    if (event->operation == CHANNELS_OP_SEND) return valid_send_plan(content, &arg, reason);
    if (event->operation == CHANNELS_OP_PUBLISH_STEP) return valid_ref_plan(&arg, reason);
    if (event->operation == CHANNELS_OP_CHECK) {
        if (arg.step == CHANNELS_STEP_CONTAINER) return valid_ref_plan(&arg, reason);
        if (arg.step <= CHANNELS_STEP_MAX) return true;
        *reason = INSTAGRAM_REFUSE_BAD_CONTENT;
        return false;
    }
    *reason = INSTAGRAM_REFUSE_UNSUPPORTED_OP;
    return false;
}

static cred_writer *writer_over(instagram_request_work *work, core_buf_t *out, char *room, size_t cap) {
    memset(&work->writer, 0, sizeof work->writer);
    if (!core_buf_init(out, room, cap)) return NULL;
    work->writer.out = out;
    return &work->writer;
}

static bool writer_done(const cred_writer *writer) {
    return writer != NULL && !core_buf_overflow(writer->out) && writer->depth == 0;
}

static void capture_user_id(instagram_request_work *work, const posting_content_view *content) {
    core_str_t user_id = {NULL, 0};
    work->user_id_bytes = 0;
    if (content == NULL) return;
    user_id = posting_content_find_route_id(content, EDITORIAL_ROUTE_ID_USER);
    if (user_id.len == 0) user_id = posting_content_find_route_id(content, EDITORIAL_ROUTE_ID_ACCOUNT);
    if (user_id.len > 0 && user_id.len <= POSTING_CONTENT_ROUTE_ID_BYTES &&
        instagram_container_id_valid(user_id, POSTING_CONTENT_ROUTE_ID_BYTES)) {
        memcpy(work->user_id_room, user_id.ptr, user_id.len);
        work->user_id_bytes = instagram_to_u8(user_id.len);
    }
}

static bool build_path_user(cred_writer *writer, const instagram_request_work *work, const char *suffix) {
    cred_open(writer, CRED_GROUP, 0);
    cred_put_literal(writer, instagram_api_version());
    cred_put_literal(writer, core_str_from_cstr("/"));
    if (work->user_id_bytes > 0) {
        cred_put_literal(writer, (core_str_t){work->user_id_room, work->user_id_bytes});
    } else {
        cred_put_name(writer, CRED_IDENTITY, instagram_identity_user_id());
    }
    cred_put_literal(writer, core_str_from_cstr(suffix));
    cred_close(writer);
    return writer_done(writer) && core_buf_len(writer->out) <= CRED_PATH_MAX;
}

static bool build_path_container(cred_writer *writer, const channels_call_arg *arg) {
    core_str_t ref = {.ptr = arg->ref, .len = arg->ref_bytes};
    cred_open(writer, CRED_GROUP, 0);
    cred_put_literal(writer, instagram_api_version());
    cred_put_literal(writer, core_str_from_cstr("/"));
    cred_put_literal(writer, ref);
    cred_put_literal(writer, core_str_from_cstr(path_status_suffix));
    cred_close(writer);
    return writer_done(writer) && core_buf_len(writer->out) <= CRED_PATH_MAX;
}

static bool build_path(instagram_request_work *work, const outcall_go *event, instagram_refuse_reason *reason) {
    channels_call_arg arg = call_arg_of(event);
    cred_writer *writer = writer_over(work, &work->path, work->path_room, sizeof work->path_room);
    bool built = false;
    if (writer == NULL) { *reason = INSTAGRAM_REFUSE_BODY_TOO_LONG; return false; }
    if (event->operation == CHANNELS_OP_SEND) built = build_path_user(writer, work, path_media_suffix);
    else if (event->operation == CHANNELS_OP_PUBLISH_STEP) built = build_path_user(writer, work, path_publish_suffix);
    else if (arg.step == CHANNELS_STEP_CONTAINER) built = build_path_container(writer, &arg);
    else built = build_path_user(writer, work, path_list_suffix);
    if (!built) *reason = INSTAGRAM_REFUSE_BODY_TOO_LONG;
    return built;
}

static bool build_auth(instagram_request_work *work) {
    cred_writer *writer = writer_over(work, &work->auth, work->auth_room, sizeof work->auth_room);
    if (writer == NULL) return false;
    cred_open(writer, CRED_GROUP, 0);
    cred_put_literal(writer, core_str_from_cstr("Bearer "));
    cred_put_name(writer, CRED_SECRET, instagram_secret_access_token());
    cred_close(writer);
    return writer_done(writer) && core_buf_len(writer->out) <= CRED_AUTHORIZATION_MAX;
}

static bool build_send_form(instagram_request_work *work, const posting_content_view *content) {
    core_str_t image_url = {.ptr = content->images[0].url, .len = content->images[0].url_len};
    core_str_t caption = content->text;
    if (!core_buf_init(&work->form, work->form_room, sizeof work->form_room)) return false;
    if (!instagram_form_encode_pair(&work->form, core_str_from_cstr("image_url"), image_url, true)) return false;
    if (caption.len > 0 && !instagram_form_encode_pair(&work->form, core_str_from_cstr("caption"), caption, false)) {
        return false;
    }
    return core_buf_len(&work->form) <= CRED_BODY_MAX;
}

static bool build_publish_form(instagram_request_work *work, const channels_call_arg *arg) {
    core_str_t ref = {.ptr = arg->ref, .len = arg->ref_bytes};
    if (!core_buf_init(&work->form, work->form_room, sizeof work->form_room)) return false;
    if (!instagram_form_encode_pair(&work->form, core_str_from_cstr("creation_id"), ref, true)) return false;
    return core_buf_len(&work->form) <= CRED_BODY_MAX;
}

static bool build_body(instagram_request_work *work, const posting_content_view *content,
                       const outcall_go *event, instagram_refuse_reason *reason) {
    channels_call_arg arg = call_arg_of(event);
    cred_writer *writer = writer_over(work, &work->body, work->body_room, sizeof work->body_room);
    bool form_ok = true;
    if (writer == NULL) { *reason = INSTAGRAM_REFUSE_BODY_TOO_LONG; return false; }
    if (event->operation == CHANNELS_OP_CHECK) return writer_done(writer);
    if (event->operation == CHANNELS_OP_SEND) form_ok = build_send_form(work, content);
    else form_ok = build_publish_form(work, &arg);
    if (!form_ok || core_buf_len(&work->form) > CRED_BODY_MAX) {
        *reason = INSTAGRAM_REFUSE_BODY_TOO_LONG;
        return false;
    }
    cred_put_literal(writer, core_buf_str(&work->form));
    if (!writer_done(writer)) { *reason = INSTAGRAM_REFUSE_BODY_TOO_LONG; return false; }
    return true;
}

bool instagram_req_build_into(instagram_request_work *work, const posting_content_view *content,
                              const outcall_go *event, instagram_refuse_reason *reason) {
    if (work == NULL) { *reason = INSTAGRAM_REFUSE_BODY_TOO_LONG; return false; }
    memset(&work->form, 0, sizeof work->form);
    memset(&work->path, 0, sizeof work->path);
    memset(&work->auth, 0, sizeof work->auth);
    memset(&work->body, 0, sizeof work->body);
    memset(&work->writer, 0, sizeof work->writer);
    work->user_id_bytes = 0;
    if (!instagram_req_plan_valid(content, event, reason)) return false;
    capture_user_id(work, content);
    if (!build_path(work, event, reason)) return false;
    if (!build_auth(work)) { *reason = INSTAGRAM_REFUSE_BODY_TOO_LONG; return false; }
    return build_body(work, content, event, reason);
}

uint32_t instagram_req_tail_bytes(const instagram_request_work *work, uint16_t operation) {
    size_t sum = method_of(operation).len + instagram_api_host().len + type_of(operation).len;
    sum += core_buf_len(&work->path) + core_buf_len(&work->auth) + core_buf_len(&work->body);
    return instagram_to_u32(sum);
}

void instagram_req_fixed_of(const instagram_request_work *work, const ev_head *head, const outcall_go *event,
                            outcall_request *fixed) {
    uint16_t operation = event->operation;
    memset(fixed, 0, sizeof *fixed);
    fixed->starts = event->starts;
    fixed->go_seq = head != NULL ? head->seq : 0;
    fixed->start_by_us = event->start_by_us;
    fixed->deadline_us = event->deadline_us;
    fixed->budget_ms = event->budget_ms <= OUTCALL_BUDGET_MAX_MS ? event->budget_ms : (uint32_t)OUTCALL_BUDGET_MAX_MS;
    fixed->answer_max = OUTCALL_ANSWER_MAX;
    fixed->method_bytes = instagram_to_u16(method_of(operation).len);
    fixed->host_bytes = instagram_to_u16(instagram_api_host().len);
    fixed->path_bytes = instagram_to_u16(core_buf_len(&work->path));
    fixed->type_bytes = instagram_to_u16(type_of(operation).len);
    fixed->auth_bytes = instagram_to_u16(core_buf_len(&work->auth));
    fixed->capture_bytes = 0;
    fixed->body_bytes = instagram_to_u32(core_buf_len(&work->body));
    fixed->to_blob = 0;
}

static unsigned char *put_part(unsigned char *place, core_str_t part) {
    if (part.len > 0) memcpy(place, part.ptr, part.len);
    return place + part.len;
}

void instagram_req_tail_of(const instagram_request_work *work, uint16_t operation, unsigned char *tail) {
    unsigned char *place = put_part(tail, method_of(operation));
    place = put_part(place, instagram_api_host());
    place = put_part(place, core_buf_str(&work->path));
    place = put_part(place, type_of(operation));
    place = put_part(place, core_buf_str(&work->auth));
    (void)put_part(place, core_buf_str(&work->body));
}

instagram_refuse_reason instagram_build_request(const posting_content_view *content, const ev_head *head,
                                                const outcall_go *event, instagram_request_dest *dest) {
    instagram_refuse_reason reason = INSTAGRAM_REFUSE_NONE;
    instagram_request_work *work;
    uint32_t needed;
    if (dest == NULL || dest->scratch == NULL || dest->fixed == NULL) return INSTAGRAM_REFUSE_BAD_CONTENT;
    void *raw_scratch = dest->scratch->bytes;
    work = raw_scratch;
    if (!instagram_req_build_into(work, content, event, &reason)) return reason;
    needed = instagram_req_tail_bytes(work, event->operation);
    if (needed > OUTCALL_TAIL_MAX || needed > dest->tail_cap || (needed > 0 && dest->tail == NULL)) {
        return INSTAGRAM_REFUSE_BODY_TOO_LONG;
    }
    instagram_req_fixed_of(work, head, event, dest->fixed);
    instagram_req_tail_of(work, event->operation, dest->tail);
    dest->tail_bytes = needed;
    return INSTAGRAM_REFUSE_NONE;
}
