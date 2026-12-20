#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/jw/jw.h"
#include "systems/posting/channels/viber/src/viber_request_part.h"

static const char viber_method[] = "POST";
static const char viber_host[] = "chatapi.viber.com";
static const char viber_path[] = "/pa/post";
static const char viber_type[] = "application/json";
static const char viber_auth_header[] = "X-Viber-Auth-Token: ";
static const char viber_secret_name[] = "VIBER_AUTH_TOKEN";

static core_str_t str_of(const char *literal) {
    return core_str_from_cstr(literal);
}

static cred_writer *start_writer(viber_request_work *work, core_buf_t *buf, char *room, size_t cap) {
    memset(&work->writer, 0, sizeof work->writer);
    if (!core_buf_init(buf, room, cap)) return NULL;
    work->writer.out = buf;
    return &work->writer;
}

static bool writer_done(const cred_writer *writer) {
    return !core_buf_overflow(writer->out) && writer->depth == 0;
}

static bool build_path_template(viber_request_work *work) {
    cred_writer *writer = start_writer(work, &work->path_buf, work->path_room, sizeof work->path_room);
    if (writer == NULL) return false;
    cred_put_literal(writer, str_of(viber_path));
    return writer_done(writer);
}

static bool build_auth_template(viber_request_work *work) {
    cred_writer *writer = start_writer(work, &work->auth_buf, work->auth_room, sizeof work->auth_room);
    if (writer == NULL) return false;
    cred_open(writer, CRED_GROUP, 0);
    cred_put_literal(writer, str_of(viber_auth_header));
    cred_put_name(writer, CRED_SECRET, str_of(viber_secret_name));
    cred_close(writer);
    return writer_done(writer);
}

static bool write_json_body(viber_request_work *work) {
    json_writer_t writer;
    if (!core_buf_init(&work->raw_buf, work->raw_room, sizeof work->raw_room)) return false;
    if (!json_w_init(&writer, &work->raw_buf)) return false;
    json_w_begin_object(&writer);
    json_w_key(&writer, str_of("from"));
    json_w_string(&writer, work->plan.member);
    json_w_key(&writer, str_of("type"));
    json_w_string(&writer, str_of(work->plan.has_media ? "picture" : "text"));
    json_w_key(&writer, str_of("text"));
    json_w_string(&writer, work->plan.text);
    if (work->plan.has_media) {
        json_w_key(&writer, str_of("media"));
        json_w_string(&writer, work->plan.media);
    }
    json_w_end_object(&writer);
    return json_w_done(&writer) && core_buf_len(&work->raw_buf) <= CRED_BODY_MAX;
}

static bool build_body_template(viber_request_work *work) {
    cred_writer *writer;
    if (!write_json_body(work)) return false;
    writer = start_writer(work, &work->body_buf, work->body_room, sizeof work->body_room);
    if (writer == NULL) return false;
    cred_put_literal(writer, core_buf_str(&work->raw_buf));
    return writer_done(writer);
}

bool viber_request_build_templates(viber_request_work *work) {
    if (!build_path_template(work)) return false;
    if (!build_auth_template(work)) return false;
    return build_body_template(work);
}

static uint16_t clamp_u16(size_t val) {
    uint16_t res = 0;
    size_t capped = val <= UINT16_MAX ? val : UINT16_MAX;
    memcpy(&res, &capped, sizeof res);
    return res;
}

static uint32_t clamp_u32(size_t val) {
    uint32_t res = 0;
    size_t capped = val <= UINT32_MAX ? val : UINT32_MAX;
    memcpy(&res, &capped, sizeof res);
    return res;
}

uint32_t viber_request_tail_bytes(const viber_request_work *work) {
    size_t total = str_of(viber_method).len + str_of(viber_host).len + str_of(viber_type).len;
    total += core_buf_len(&work->path_buf) + core_buf_len(&work->auth_buf) + core_buf_len(&work->body_buf);
    return clamp_u32(total);
}

void viber_request_fill_fixed(const viber_request_work *work, const ev_head *head, const outcall_go *event,
                              outcall_request *out_fixed) {
    uint32_t budget = event->budget_ms <= OUTCALL_BUDGET_MAX_MS ? event->budget_ms : OUTCALL_BUDGET_MAX_MS;
    memset(out_fixed, 0, sizeof *out_fixed);
    out_fixed->starts = event->starts;
    out_fixed->go_seq = head->seq;
    out_fixed->start_by_us = event->start_by_us;
    out_fixed->deadline_us = event->deadline_us;
    out_fixed->budget_ms = budget;
    out_fixed->answer_max = OUTCALL_ANSWER_MAX;
    out_fixed->method_bytes = clamp_u16(str_of(viber_method).len);
    out_fixed->host_bytes = clamp_u16(str_of(viber_host).len);
    out_fixed->path_bytes = clamp_u16(core_buf_len(&work->path_buf));
    out_fixed->type_bytes = clamp_u16(str_of(viber_type).len);
    out_fixed->auth_bytes = clamp_u16(core_buf_len(&work->auth_buf));
    out_fixed->capture_bytes = 0;
    out_fixed->body_bytes = clamp_u32(core_buf_len(&work->body_buf));
    out_fixed->to_blob = 0;
}

static unsigned char *put_part(unsigned char *place, core_str_t part) {
    if (part.len > 0) memcpy(place, part.ptr, part.len);
    return place + part.len;
}

void viber_request_write_tail(const viber_request_work *work, unsigned char *tail) {
    unsigned char *place = put_part(tail, str_of(viber_method));
    place = put_part(place, str_of(viber_host));
    place = put_part(place, core_buf_str(&work->path_buf));
    place = put_part(place, str_of(viber_type));
    place = put_part(place, core_buf_str(&work->auth_buf));
    (void)put_part(place, core_buf_str(&work->body_buf));
}
