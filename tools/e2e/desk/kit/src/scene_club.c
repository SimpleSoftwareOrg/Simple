#include <string.h>

#include "tools/e2e/desk/kit/desk_scene_kit.h"

enum {
    DESK_SCENE_ACTION_NONE = 0,
    DESK_SCENE_ACTION_CLAIM = 1,
    DESK_SCENE_ACTION_REPORT = 2,
    DESK_SCENE_ACTION_RENEW = 3,
    DESK_SCENE_ACTION_BLOB = 4
};

static const char desk_scene_job_reply_a[] =
    "{\"status\":\"job\",\"job_id\":\"0102030405060708090a0b0c0d0e0f10\","
    "\"pub_id\":\"1112131415161718191a1b1c1d1e1f20\",\"playbook_hash\":\"";
static const char desk_scene_job_reply_a2[] =
    "{\"status\":\"job\",\"job_id\":\"2122232425262728292a2b2c2d2e2f30\","
    "\"pub_id\":\"3132333435363738393a3b3c3d3e3f40\",\"playbook_hash\":\"";
static const char desk_scene_job_reply_b[] =
    "\",\"content_hash\":\"cccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc\",\"lease_seq\":";

uint32_t desk_scene_detect_action(core_str_t body) {
    if (desk_scene_has_text(body.ptr, body.len, "\"action\":\"desk_claim\"")) return DESK_SCENE_ACTION_CLAIM;
    if (desk_scene_has_text(body.ptr, body.len, "\"action\":\"desk_report\"")) return DESK_SCENE_ACTION_REPORT;
    if (desk_scene_has_text(body.ptr, body.len, "\"action\":\"desk_renew\"")) return DESK_SCENE_ACTION_RENEW;
    if (desk_scene_has_text(body.ptr, body.len, "\"action\":\"desk_blob\"")) return DESK_SCENE_ACTION_BLOB;
    return DESK_SCENE_ACTION_NONE;
}

static void desk_scene_put_escaped(core_buf_t *out, core_str_t inner) {
    for (size_t idx = 0u; idx < inner.len; idx++) {
        unsigned char byte = desk_scene_byte_of(inner.ptr, idx);
        if (byte == '"' || byte == '\\') {
            core_buf_put_char(out, '\\');
            core_buf_put_char(out, desk_scene_char_of(byte));
        } else if (byte == '\n') {
            core_buf_put_str(out, core_str_from_cstr("\\n"));
        } else if (byte == '\r') {
            core_buf_put_str(out, core_str_from_cstr("\\r"));
        } else if (byte == '\t') {
            core_buf_put_str(out, core_str_from_cstr("\\t"));
        } else {
            core_buf_put_char(out, desk_scene_char_of(byte));
        }
    }
}

bool desk_scene_build_club_reply(uint32_t request_id, core_str_t inner, bool is_error, core_buf_t *out) {
    if (out == NULL) return false;
    core_buf_put_str(out, core_str_from_cstr("{\"jsonrpc\":\"2.0\",\"id\":"));
    core_buf_put_u64(out, (uint64_t)request_id);
    core_buf_put_str(out, core_str_from_cstr(",\"result\":{\"content\":[{\"type\":\"text\",\"text\":\""));
    desk_scene_put_escaped(out, inner);
    core_buf_put_str(out, core_str_from_cstr("\"}],\"isError\":"));
    core_buf_put_str(out, core_str_from_cstr(is_error ? "true" : "false"));
    core_buf_put_str(out, core_str_from_cstr("}}"));
    return !core_buf_overflow(out);
}

static const char *desk_scene_claim_prefix(const desk_scene *scene) {
    return scene->claim_served == 0u ? desk_scene_job_reply_a : desk_scene_job_reply_a2;
}

static uint64_t desk_scene_claim_lease(const desk_scene *scene) {
    return (uint64_t)DESK_SCENE_LEASE_SEQ + (uint64_t)scene->claim_served;
}

bool desk_scene_build_claim_inner(const desk_scene *scene, core_buf_t *out) {
    core_buf_put_str(out, core_str_from_cstr(desk_scene_claim_prefix(scene)));
    core_buf_put_str(out, core_str_from_cstr(scene->playbook_hash_hex));
    core_buf_put_str(out, core_str_from_cstr(desk_scene_job_reply_b));
    core_buf_put_u64(out, desk_scene_claim_lease(scene));
    core_buf_put_str(out, core_str_from_cstr(",\"lease_end_utc\":"));
    core_buf_put_u64(out, (uint64_t)DESK_SCENE_LEASE_END_UTC);
    core_buf_put_str(out, core_str_from_cstr(",\"site_id\":1,\"flags\":"));
    core_buf_put_u64(out, (uint64_t)scene->job_flags);
    core_buf_put_str(out, core_str_from_cstr(",\"text_hash\":\""));
    core_buf_put_str(out, core_str_from_cstr(scene->field_hash_hex));
    core_buf_put_str(out, core_str_from_cstr("\",\"text_bytes\":"));
    core_buf_put_u64(out, (uint64_t)scene->field_object_len);
    core_buf_put_str(out, core_str_from_cstr(",\"images\":[]}"));
    return !core_buf_overflow(out);
}

bool desk_scene_build_blob_inner(const desk_scene *scene, core_buf_t *out) {
    core_buf_put(out, scene->field_object, scene->field_object_len);
    return !core_buf_overflow(out);
}

static bool desk_scene_read_field(core_str_t body, const char *key, char *out, size_t cap) {
    core_buf_t target;
    out[0] = '\0';
    if (!core_buf_init(&target, out, cap)) return false;
    return desk_scene_extract_json_string(body, key, &target);
}

void desk_scene_note_report(desk_scene *scene, core_str_t body) {
    uint64_t number = 0u;
    bool flag = false;
    scene->report_requests++;
    (void)desk_scene_read_field(body, "result", scene->report_result, sizeof scene->report_result);
    (void)desk_scene_read_field(body, "reason", scene->report_reason, sizeof scene->report_reason);
    (void)desk_scene_read_field(body, "url", scene->report_url, sizeof scene->report_url);
    scene->report_stop_reason = 0u;
    scene->report_submitted = 0u;
    if (desk_scene_extract_json_u64(body, "stop_reason", &number) && number <= 255u) {
        scene->report_stop_reason = desk_scene_u8_of((uint32_t)number);
    }
    if (desk_scene_extract_json_bool(body, "submitted", &flag)) scene->report_submitted = flag ? 1u : 0u;
}

static void desk_scene_store_header_part(core_str_t part, char *dst, size_t cap) {
    size_t len = part.ptr == NULL ? 0u : (part.len < cap ? part.len : cap - 1u);
    if (len > 0u) memcpy(dst, part.ptr, len);
    dst[len] = '\0';
}

static void desk_scene_store_headers(desk_scene_club_req *recorded, const https_wire *wire) {
    recorded->header_count = wire->header_count <= 4u ? wire->header_count : 4u;
    for (uint8_t index = 0u; index < recorded->header_count; index++) {
        desk_scene_store_header_part(wire->header_names[index], recorded->header_names[index],
                                     DESK_SCENE_HEADER_NAME_MAX + 1u);
        desk_scene_store_header_part(wire->header_values[index], recorded->header_values[index],
                                     DESK_SCENE_HEADER_VALUE_MAX + 1u);
    }
}

static void desk_scene_record_request(desk_scene *scene, const https_wire *wire) {
    desk_scene_club_req *recorded;
    if (scene->club_req_count >= DESK_SCENE_CLUB_REQS_MAX) return;
    recorded = &scene->club_reqs[scene->club_req_count];
    memset(recorded, 0, sizeof *recorded);
    recorded->body_len = desk_scene_u32_of(wire->body.len < DESK_SCENE_CLUB_BODY_MAX ?
                                           wire->body.len : DESK_SCENE_CLUB_BODY_MAX);
    recorded->auth_len = desk_scene_u32_of(wire->authorization.len < DESK_SCENE_CLUB_AUTH_MAX ?
                                           wire->authorization.len : DESK_SCENE_CLUB_AUTH_MAX);
    if (recorded->body_len > 0u) memcpy(recorded->body, wire->body.ptr, recorded->body_len);
    if (recorded->auth_len > 0u) memcpy(recorded->auth, wire->authorization.ptr, recorded->auth_len);
    desk_scene_store_headers(recorded, wire);
}

static bool desk_scene_club_inner(const desk_scene *scene, uint32_t action, core_buf_t *inner) {
    if (action == DESK_SCENE_ACTION_CLAIM && scene->claim_served >= scene->claim_limit) {
        core_buf_put_str(inner, core_str_from_cstr("{\"status\":\"none\"}"));
        return true;
    }
    if (action == DESK_SCENE_ACTION_CLAIM) return desk_scene_build_claim_inner(scene, inner);
    if (action == DESK_SCENE_ACTION_BLOB) return desk_scene_build_blob_inner(scene, inner);
    if (action == DESK_SCENE_ACTION_REPORT) {
        core_buf_put_str(inner, core_str_from_cstr("{\"status\":\"ok\"}"));
        return true;
    }
    if (action == DESK_SCENE_ACTION_RENEW) {
        core_buf_put_str(inner, core_str_from_cstr("{\"status\":\"ok\",\"lease_end_utc\":1800100000}"));
        return true;
    }
    return false;
}

static void desk_scene_note_action(desk_scene *scene, uint32_t action, core_str_t body) {
    if (action == DESK_SCENE_ACTION_CLAIM) {
        scene->claim_requests++;
    } else if (action == DESK_SCENE_ACTION_REPORT) {
        desk_scene_note_report(scene, body);
    } else if (action == DESK_SCENE_ACTION_RENEW) {
        scene->renew_requests++;
    } else if (action == DESK_SCENE_ACTION_BLOB) {
        scene->blob_requests++;
    }
}

static https_outcome desk_scene_serve(desk_scene *scene, core_str_t body, uint32_t *out_len) {
    core_buf_t inner_buf;
    core_buf_t out_buf;
    uint32_t action = desk_scene_detect_action(body);
    bool claimed = action == DESK_SCENE_ACTION_CLAIM && scene->claim_served < scene->claim_limit;
    if (!core_buf_init(&inner_buf, scene->club_inner, sizeof scene->club_inner) ||
        !desk_scene_club_inner(scene, action, &inner_buf)) return HTTPS_BAD_ANSWER;
    if (claimed) scene->claim_served++;
    if (!core_buf_init(&out_buf, scene->club_out, sizeof scene->club_out)) return HTTPS_TOO_LARGE;
    if (!desk_scene_build_club_reply(desk_scene_request_id(body), core_buf_str(&inner_buf), false,
                                     &out_buf)) return HTTPS_TOO_LARGE;
    *out_len = desk_scene_u32_of(core_buf_len(&out_buf));
    return HTTPS_ANSWERED;
}

https_outcome desk_scene_exchange(void *context, const https_exchange *call, https_reply *reply) {
    desk_scene *scene = context;
    core_str_t body;
    uint32_t body_len = 0u;
    https_outcome outcome;
    if (scene == NULL || call == NULL || call->wire == NULL || reply == NULL) return HTTPS_UNREACHABLE;
    memset(reply, 0, sizeof *reply);
    body = call->wire->body;
    desk_scene_record_request(scene, call->wire);
    scene->club_req_count++;
    desk_scene_note_action(scene, desk_scene_detect_action(body), body);
    outcome = desk_scene_serve(scene, body, &body_len);
    if (outcome != HTTPS_ANSWERED) return outcome;
    if (body_len > call->capacity) return HTTPS_TOO_LARGE;
    memcpy(call->answer, scene->club_out, body_len);
    *reply = (https_reply){.status = 200u, .exchanged = 1u, .body_len = body_len};
    return HTTPS_ANSWERED;
}
