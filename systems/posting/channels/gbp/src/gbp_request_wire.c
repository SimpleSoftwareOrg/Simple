#include <string.h>

#include "systems/posting/channels/gbp/src/gbp_request_part.h"

static const char gbp_method_get[] = "GET"; static const char gbp_method_post[] = "POST";
static const char gbp_method_patch[] = "PATCH"; static const char gbp_method_delete[] = "DELETE";
static const char gbp_host_api[] = "mybusiness.googleapis.com"; static const char gbp_host_oauth[] = "oauth2.googleapis.com";
static const char gbp_type_json[] = "application/json"; static const char gbp_type_form[] = "application/x-www-form-urlencoded";
static const char gbp_edit_mask[] = "?updateMask=summary"; static const char gbp_edit_mask_event[] = ",event.title,event.schedule";
static const char gbp_check_query[] = "?pageSize=100";
static const char gbp_edit_mask_cta[] = ",callToAction";

static core_str_t str_of(const char *value) {
    return core_str_from_cstr(value);
}

static uint16_t checked_u16(size_t value) {
    uint16_t result = 0; if (value > UINT16_MAX) return 0;
    memcpy(&result, &value, sizeof result); return result;
}

static uint32_t checked_u32(size_t value) {
    uint32_t result = 0; if (value > UINT32_MAX) return 0;
    memcpy(&result, &value, sizeof result); return result;
}

static core_str_t method_of(uint16_t operation) {
    if (operation == CHANNELS_OP_EDIT) return str_of(gbp_method_patch); if (operation == CHANNELS_OP_DELETE) return str_of(gbp_method_delete);
    if (operation == CHANNELS_OP_CHECK) return str_of(gbp_method_get); return str_of(gbp_method_post);
}

static core_str_t host_of(uint16_t operation) {
    return str_of(operation == CHANNELS_OP_TOKEN_REFRESH ? gbp_host_oauth : gbp_host_api);
}

static core_str_t type_of(uint16_t operation) {
    if (operation == CHANNELS_OP_TOKEN_REFRESH) return str_of(gbp_type_form);
    if (operation == CHANNELS_OP_SEND || operation == CHANNELS_OP_EDIT) return str_of(gbp_type_json); return str_of("");
}

static cred_writer *start_writer(gbp_request_work *work, core_buf_t *out, char *room, size_t cap) {
    memset(&work->writer, 0, sizeof work->writer); if (!core_buf_init(out, room, cap)) return NULL;
    work->writer.out = out; return &work->writer;
}

static bool done_writer(const cred_writer *writer) {
    return !core_buf_overflow(writer->out) && writer->depth == 0;
}

static void put_location_path(cred_writer *writer, const gbp_request_work *work) {
    cred_put_literal(writer, str_of("/v4/accounts/"));
    if (work->account_len > 0) cred_put_literal(writer, (core_str_t){work->account_id, work->account_len});
    else cred_put_name(writer, CRED_IDENTITY, str_of("GBP_ACCOUNT_ID")); cred_put_literal(writer, str_of("/locations/"));
    if (work->location_len > 0) cred_put_literal(writer, (core_str_t){work->location_id, work->location_len});
    else cred_put_name(writer, CRED_IDENTITY, str_of("GBP_LOCATION_ID")); cred_put_literal(writer, str_of("/localPosts"));
}

static void put_named_path(cred_writer *writer, const gbp_request_work *work, core_str_t remote_name,
                           core_str_t post_ref) {
    if (remote_name.len > 0) {
        cred_put_literal(writer, str_of("/v4/")); cred_put_literal(writer, remote_name);
        return;
    }
    put_location_path(writer, work); cred_put_literal(writer, str_of("/"));
    cred_put_literal(writer, post_ref);
}

static void put_edit_mask(cred_writer *writer, const gbp_request_work *work) {
    if (work->operation != CHANNELS_OP_EDIT) return;
    cred_put_literal(writer, str_of(gbp_edit_mask));
    if (work->is_written == 0) cred_put_literal(writer, str_of(gbp_edit_mask_event));
    if (work->has_cta != 0) cred_put_literal(writer, str_of(gbp_edit_mask_cta));
}

bool gbp_req_path_template(gbp_request_work *work, core_str_t remote_name, core_str_t post_ref) {
    cred_writer *writer = start_writer(work, &work->path, work->path_room, sizeof work->path_room); if (writer == NULL) return false;
    if (work->operation == CHANNELS_OP_TOKEN_REFRESH) {
        cred_put_literal(writer, str_of("/token"));
    } else if (work->operation == CHANNELS_OP_SEND) {
        put_location_path(writer, work);
    } else if (work->operation == CHANNELS_OP_CHECK && remote_name.len == 0 && post_ref.len == 0) {
        put_location_path(writer, work); cred_put_literal(writer, str_of(gbp_check_query));
    } else {
        put_named_path(writer, work, remote_name, post_ref);
        put_edit_mask(writer, work);
    }
    return done_writer(writer);
}

bool gbp_req_auth_template(gbp_request_work *work) {
    cred_writer *writer = start_writer(work, &work->auth, work->auth_room, sizeof work->auth_room); if (writer == NULL) return false;
    if (work->operation == CHANNELS_OP_TOKEN_REFRESH) return true; cred_open(writer, CRED_GROUP, 0);
    cred_put_literal(writer, str_of("Bearer ")); cred_put_name(writer, CRED_TAKEN, str_of("access_token"));
    cred_close(writer); return done_writer(writer);
}

bool gbp_req_capture_template(gbp_request_work *work) {
    cred_writer *writer = start_writer(work, &work->capture, work->capture_room, sizeof work->capture_room); if (writer == NULL) return false;
    if (work->operation != CHANNELS_OP_TOKEN_REFRESH) return true; cred_put_name(writer, CRED_TAKEN, str_of("access_token"));
    cred_put_plain(writer, CRED_PLAIN_NUMBER, GBP_TOKEN_LIFE_MAX_S, str_of("expires_in")); return done_writer(writer);
}

static void put_percent_secret(cred_writer *writer, const char *name) {
    cred_open(writer, CRED_PERCENT, 0); cred_put_name(writer, CRED_SECRET, str_of(name));
    cred_close(writer);
}

bool gbp_req_body_template(gbp_request_work *work, bool is_refresh) {
    cred_writer *writer = start_writer(work, &work->body, work->body_room, sizeof work->body_room); if (writer == NULL) return false;
    if (is_refresh) {
        cred_put_literal(writer, str_of("grant_type=refresh_token&client_id=")); put_percent_secret(writer, "GBP_CLIENT_ID");
        cred_put_literal(writer, str_of("&client_secret=")); put_percent_secret(writer, "GBP_CLIENT_SECRET");
        cred_put_literal(writer, str_of("&refresh_token=")); put_percent_secret(writer, "GBP_REFRESH_TOKEN");
    } else if (core_buf_len(&work->text) > 0) {
        cred_put_literal(writer, core_buf_str(&work->text));
    }
    return done_writer(writer);
}

static size_t sum_tail_bytes(const gbp_request_work *work) {
    size_t total = method_of(work->operation).len + host_of(work->operation).len + type_of(work->operation).len;
    total += core_buf_len(&work->path) + core_buf_len(&work->auth) + core_buf_len(&work->capture); total += core_buf_len(&work->body);
    return total;
}

static unsigned char *copy_part(unsigned char *dest, core_str_t part) {
    if (part.len > 0) memcpy(dest, part.ptr, part.len); return dest + part.len;
}

uint32_t gbp_req_tail_bytes(const gbp_request_work *work) {
    return checked_u32(sum_tail_bytes(work));
}

void gbp_req_fixed_of(const gbp_request_work *work, const outcall_go *outgoing, uint64_t go_seq,
                      outcall_request *fixed) {
    uint32_t budget = outgoing->budget_ms <= OUTCALL_BUDGET_MAX_MS ? outgoing->budget_ms : OUTCALL_BUDGET_MAX_MS; memset(fixed, 0, sizeof *fixed);
    fixed->starts = outgoing->starts; fixed->go_seq = go_seq;
    fixed->start_by_us = outgoing->start_by_us; fixed->deadline_us = outgoing->deadline_us;
    fixed->budget_ms = budget; fixed->answer_max = OUTCALL_ANSWER_MAX;
    fixed->method_bytes = checked_u16(method_of(work->operation).len); fixed->host_bytes = checked_u16(host_of(work->operation).len);
    fixed->path_bytes = checked_u16(core_buf_len(&work->path)); fixed->type_bytes = checked_u16(type_of(work->operation).len);
    fixed->auth_bytes = checked_u16(core_buf_len(&work->auth)); fixed->capture_bytes = checked_u16(core_buf_len(&work->capture));
    fixed->body_bytes = checked_u32(core_buf_len(&work->body));
}

void gbp_req_tail_of(const gbp_request_work *work, unsigned char *tail) {
    unsigned char *cursor = copy_part(tail, method_of(work->operation)); cursor = copy_part(cursor, host_of(work->operation));
    cursor = copy_part(cursor, core_buf_str(&work->path)); cursor = copy_part(cursor, type_of(work->operation));
    cursor = copy_part(cursor, core_buf_str(&work->auth)); cursor = copy_part(cursor, core_buf_str(&work->capture));
    (void)copy_part(cursor, core_buf_str(&work->body));
}

bool gbp_req_emit_built(gbp_request_work *work, const outcall_go *outgoing, uint64_t go_seq, gbp_request_built *built) {
    size_t total = sum_tail_bytes(work); if (built == NULL || total > GBP_REQUEST_TAIL_ROOM || total > OUTCALL_TAIL_MAX) return false;
    gbp_req_fixed_of(work, outgoing, go_seq, &built->fixed); built->tail_len = checked_u32(total);
    gbp_req_tail_of(work, built->tail); return true;
}
