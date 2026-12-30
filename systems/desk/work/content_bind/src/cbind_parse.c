#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/hex.h"
#include "lib/base/core/narrow.h"
#include "lib/fmt/cred/cred.h"
#include "lib/fmt/jpull/jpull.h"
#include "lib/fmt/jw/jw.h"
#include "lib/fmt/sha256/sha256.h"
#include "lib/fmt/url/url.h"
#include "systems/desk/work/content_bind/src/cbind_internal.h"

enum { HEADER_VERSION = 0, HEADER_METHOD = 1, HEADER_TOOL = 2, CBIND_HEADER_COUNT = 3, CBIND_HEADER_EXTRA_BYTES = 65 };
enum { JSON_SHORT_ESCAPE_BYTES = sizeof "\\\"" - 1, TEXT_BLOB_DEPTH_MAX = 2 };
enum { REQUEST_METHOD_BYTES = sizeof "POST" - 1, REQUEST_TYPE_BYTES = sizeof "application/json" - 1 };

static const core_str_t cbind_header_names[CBIND_HEADER_COUNT] = {
    {.ptr = "MCP-Protocol-Version", .len = sizeof "MCP-Protocol-Version" - 1u},
    {.ptr = "Mcp-Method", .len = sizeof "Mcp-Method" - 1u},
    {.ptr = "Mcp-Name", .len = sizeof "Mcp-Name" - 1u}
};

static const core_str_t cbind_header_values[CBIND_HEADER_COUNT] = {
    {.ptr = "2026-07-28", .len = sizeof "2026-07-28" - 1u},
    {.ptr = "tools/call", .len = sizeof "tools/call" - 1u},
    {.ptr = "posting", .len = sizeof "posting" - 1u}
};

uint32_t cbind_u32_of(size_t value) {
    uint32_t out = 0u;
    size_t clamped = value > UINT32_MAX ? UINT32_MAX : value;
    memcpy(&out, &clamped, sizeof out);
    return out;
}

bool cbind_all_zero(const uint8_t *bytes, size_t count) {
    for (size_t idx = 0u; idx < count; idx++) {
        if (bytes[idx] != 0u) return false;
    }
    return true;
}

static bool cbind_secret_char_ok(unsigned char byte_val) {
    if (byte_val >= 'A' && byte_val <= 'Z') return true;
    if (byte_val >= 'a' && byte_val <= 'z') return true;
    if (byte_val >= '0' && byte_val <= '9') return true;
    return byte_val == '_' || byte_val == '-' || byte_val == '.';
}

static bool cbind_secret_name_ok(core_str_t name) {
    if (name.len == 0u || name.len > WORK_CLUB_SECRET_MAX) return false;
    for (size_t idx = 0u; idx < name.len; idx++) {
        if (!cbind_secret_char_ok((unsigned char)name.ptr[idx])) return false;
    }
    return true;
}

static bool cbind_config_hdr_ok(const work_club_config_set *header, ev_bytes tail) {
    size_t total;
    if (header == NULL || header->host_bytes == 0u || header->host_bytes > WORK_CLUB_HOST_MAX) return false;
    if (header->path_bytes > WORK_CLUB_PATH_MAX || header->secret_name_bytes > WORK_CLUB_SECRET_MAX) return false;
    total = (size_t)header->host_bytes + header->path_bytes + header->secret_name_bytes;
    return tail.bytes != NULL && tail.len == total;
}

bool cbind_config_valid(const work_club_config_set *header, ev_bytes tail) {
    core_str_t host;
    core_str_t path;
    core_str_t secret;
    if (!cbind_config_hdr_ok(header, tail)) return false;
    host = (core_str_t){(const char *)tail.bytes, header->host_bytes};
    path = (core_str_t){(const char *)(tail.bytes + header->host_bytes), header->path_bytes};
    secret = (core_str_t){(const char *)(tail.bytes + header->host_bytes + header->path_bytes), header->secret_name_bytes};
    if (!http_host_valid(host)) return false;
    if (path.len > 0u && path.ptr[0] != '/') return false;
    return secret.len == 0u || cbind_secret_name_ok(secret);
}

static uint32_t cbind_raw_json_str_len(core_str_t doc, size_t open_quote) {
    size_t pos = open_quote + 1u;
    if (open_quote >= doc.len || doc.ptr[open_quote] != '"') return 0u;
    while (pos < doc.len) {
        if (doc.ptr[pos] == '\\') {
            if (pos + 1u >= doc.len) return 0u;
            pos += JSON_SHORT_ESCAPE_BYTES;
            continue;
        }
        if (doc.ptr[pos] == '"') return cbind_u32_of(pos - open_quote + 1u);
        pos += 1u;
    }
    return 0u;
}

typedef struct cbind_parse_scan {
    core_str_t doc;
    cbind_text_parsed *parsed;
    uint32_t seen_mask;
    uint16_t depth;
    uint8_t pending_code;
    uint8_t failed;
} cbind_parse_scan;

static bool cbind_store_field_val(cbind_parse_scan *scan, const jpull_tok_t *tok) {
    uint32_t raw_len = cbind_raw_json_str_len(scan->doc, tok->offset);
    uint32_t events = 0u;
    uint32_t bad = 0u;
    work_content_field *slot;
    if (tok->kind != JP_STRING || tok->overlong || raw_len < WORK_CONTENT_QUOTES_BYTES) return false;
    if (scan->parsed->field_count >= WORK_CONTENT_TEXT_FIELDS_MAX) return false;
    if (!cbind_check_text(tok->text, &events, &bad)) scan->parsed->untypeable_count += bad == 0u ? 1u : bad;
    slot = &scan->parsed->fields[scan->parsed->field_count];
    memset(slot, 0, sizeof *slot);
    if (bad == 0u && !sha256_of(tok->text.ptr == NULL ? "" : tok->text.ptr, tok->text.len, slot->field_hash)) {
        return false;
    }
    slot->offset = cbind_u32_of(tok->offset);
    slot->length = raw_len;
    slot->key_events = events;
    slot->field_code = scan->pending_code;
    scan->parsed->field_count += 1u;
    return true;
}

static bool cbind_on_parse_key(cbind_parse_scan *scan, const jpull_tok_t *tok) {
    uint8_t code;
    uint32_t bit;
    if (scan->depth != 1u || scan->pending_code != 0u || tok->overlong) return false;
    code = cbind_field_code_of(tok->text);
    bit = code > 0u ? (UINT32_C(1) << code) : 0u;
    if (code == 0u || (scan->seen_mask & bit) != 0u) return false;
    scan->seen_mask |= bit;
    scan->pending_code = code;
    return true;
}

static bool cbind_on_parse_token_body(cbind_parse_scan *scan, jpull_kind_t kind, const jpull_tok_t *tok) {
    if (kind == JP_KEY) return cbind_on_parse_key(scan, tok);
    if (scan->depth == 1u && scan->pending_code != 0u && cbind_store_field_val(scan, tok)) {
        scan->pending_code = 0u;
        return true;
    }
    return false;
}

static void cbind_on_parse_token(cbind_parse_scan *scan, jpull_kind_t kind, const jpull_tok_t *tok) {
    if (kind == JP_BEGIN_OBJ && scan->depth == 0u) { scan->depth = 1u; return; }
    if (kind == JP_END_OBJ && scan->depth == 1u && scan->pending_code == 0u) { scan->depth = 0u; return; }
    scan->failed = cbind_on_parse_token_body(scan, kind, tok) ? 0u : 1u;
}

static bool cbind_run_parse_loop(jpull_t *parser, cbind_parse_scan *scan) {
    jpull_tok_t tok;
    for (;;) {
        jpull_kind_t kind = jpull_next(parser, &tok);
        if (kind == JP_END) return scan->failed == 0u && scan->depth == 0u;
        if (kind == JP_ERROR || kind == JP_NEED_MORE) return false;
        cbind_on_parse_token(scan, kind, &tok);
        if (scan->failed != 0u) return false;
    }
}

bool cbind_parse_text_blob(core_str_t text, unsigned char *scratch, size_t scratch_cap, cbind_text_parsed *out_parsed) {
    jpull_t parser;
    jpull_limits_t limits = {TEXT_BLOB_DEPTH_MAX, WORK_CONTENT_TEXT_MAX, false};
    cbind_parse_scan scan = {.doc = text, .parsed = out_parsed};
    if (out_parsed == NULL || scratch == NULL || scratch_cap < WORK_CONTENT_TEXT_MAX) return false;
    memset(out_parsed, 0, sizeof *out_parsed);
    if (text.ptr == NULL || text.len == 0u || text.len > WORK_CONTENT_TEXT_MAX) return false;
    if (!jpull_init(&parser, scratch, scratch_cap, &limits) || !jpull_feed(&parser, text, true)) return false;
    return cbind_run_parse_loop(&parser, &scan);
}

static void cbind_put_kv(json_writer_t *writer, const char *key, core_str_t val) {
    json_w_key(writer, core_str_from_cstr(key));
    json_w_string(writer, val);
}

static void cbind_put_hex(json_writer_t *writer, const char *key, const uint8_t *bytes, size_t count) {
    char hex[WORK_CONTENT_HASH_BYTES * CORE_HEX_SIGNS_OF_BYTE];
    if (count > WORK_CONTENT_HASH_BYTES) return;
    core_hex_write(hex, bytes, count);
    cbind_put_kv(writer, key, (core_str_t){hex, count * CORE_HEX_SIGNS_OF_BYTE});
}

static void cbind_write_blob_args(json_writer_t *writer, const cbind_job *job, const uint8_t blob_hash[32]) {
    json_w_key(writer, core_str_from_cstr("arguments"));
    json_w_begin_object(writer);
    cbind_put_kv(writer, "action", core_str_from_cstr("desk_blob"));
    cbind_put_hex(writer, "job_id", job->job_id, WORK_CONTENT_ID_BYTES);
    json_w_key(writer, core_str_from_cstr("lease_seq"));
    json_w_u64(writer, job->lease_seq);
    cbind_put_hex(writer, "hash", blob_hash, WORK_CONTENT_HASH_BYTES);
    json_w_end_object(writer);
}

static void cbind_write_blob_meta(json_writer_t *writer) {
    json_w_key(writer, core_str_from_cstr("_meta"));
    json_w_begin_object(writer);
    cbind_put_kv(writer, "io.modelcontextprotocol/protocolVersion", core_str_from_cstr("2026-07-28"));
    json_w_key(writer, core_str_from_cstr("io.modelcontextprotocol/clientCapabilities"));
    json_w_begin_object(writer);
    json_w_end_object(writer);
    json_w_end_object(writer);
}

static void cbind_write_blob_envelope(json_writer_t *writer, const content_bind_state *state, uint32_t call_id,
                                      const uint8_t blob_hash[32]) {
    json_w_begin_object(writer);
    cbind_put_kv(writer, "jsonrpc", core_str_from_cstr("2.0"));
    json_w_key(writer, core_str_from_cstr("id"));
    json_w_u64(writer, call_id == 0u ? 1u : call_id);
    cbind_put_kv(writer, "method", core_str_from_cstr("tools/call"));
    json_w_key(writer, core_str_from_cstr("params"));
    json_w_begin_object(writer);
    cbind_put_kv(writer, "name", core_str_from_cstr("posting"));
    cbind_write_blob_args(writer, &state->job, blob_hash);
    cbind_write_blob_meta(writer);
    json_w_end_object(writer);
    json_w_end_object(writer);
}

static bool cbind_write_blob_body(const content_bind_state *state, uint32_t call_id, unsigned char *room, uint32_t *out_bytes) {
    core_buf_t buf;
    json_writer_t writer;
    uint8_t blob_hash[32];
    uint32_t expected_len = 0u;
    if (!cbind_expected_blob(state, state->fetch_slot, blob_hash, &expected_len)) return false;
    if (!core_buf_init(&buf, (char *)room, CBIND_REQ_JSON_MAX) || !json_w_init(&writer, &buf)) return false;
    cbind_write_blob_envelope(&writer, state, call_id, blob_hash);
    if (!json_w_done(&writer) || core_buf_len(&buf) > CBIND_REQ_JSON_MAX) return false;
    *out_bytes = cbind_u32_of(core_buf_len(&buf));
    return true;
}

static bool cbind_wrap_lit(unsigned char *room, size_t cap, core_str_t lit, uint32_t *out_bytes) {
    core_buf_t buf;
    cred_writer writer = {0};
    if (!core_buf_init(&buf, (char *)room, cap)) return false;
    writer.out = &buf;
    cred_put_literal(&writer, lit);
    if (core_buf_overflow(&buf) || writer.depth != 0u || core_buf_len(&buf) > cap) return false;
    *out_bytes = cbind_u32_of(core_buf_len(&buf));
    return true;
}

static bool cbind_wrap_auth(const cbind_config *cfg, unsigned char *room, uint32_t *out_bytes) {
    core_buf_t buf;
    cred_writer writer = {0};
    core_str_t name = {cfg->secret_name, cfg->secret_name_bytes};
    if (name.len == 0u) name = core_str_from_cstr("DESK_CLUB_TOKEN");
    if (!core_buf_init(&buf, (char *)room, CBIND_REQ_AUTH_MAX)) return false;
    writer.out = &buf;
    cred_open(&writer, CRED_GROUP, 0u);
    cred_put_literal(&writer, core_str_from_cstr("Bearer "));
    cred_put_name(&writer, CRED_SECRET, name);
    cred_close(&writer);
    if (core_buf_overflow(&buf) || writer.depth != 0u || core_buf_len(&buf) > CBIND_REQ_AUTH_MAX) return false;
    *out_bytes = cbind_u32_of(core_buf_len(&buf));
    return true;
}

static unsigned char *cbind_append(unsigned char *dst, const void *src, size_t len) {
    if (len > 0u) memcpy(dst, src, len);
    return dst + len;
}

typedef struct cbind_req_rooms {
    unsigned char *json_room;
    unsigned char *path_room;
    unsigned char *auth_room;
    unsigned char *body_room;
    uint32_t json_len;
    uint32_t path_len;
    uint32_t auth_len;
    uint32_t body_len;
} cbind_req_rooms;

static void cbind_init_headers(outcall_request_headers *fixed) {
    fixed->header_count = CBIND_HEADER_COUNT;
    fixed->header_name_bytes_1 = core_at_most_u8(cbind_header_names[HEADER_VERSION].len, CBIND_HEADER_EXTRA_BYTES);
    fixed->header_name_bytes_2 = core_at_most_u8(cbind_header_names[HEADER_METHOD].len, CBIND_HEADER_EXTRA_BYTES);
    fixed->header_name_bytes_3 = core_at_most_u8(cbind_header_names[HEADER_TOOL].len, CBIND_HEADER_EXTRA_BYTES);
    fixed->header_value_bytes_1 = core_at_most_u8(cbind_header_values[HEADER_VERSION].len, CBIND_HEADER_EXTRA_BYTES);
    fixed->header_value_bytes_2 = core_at_most_u8(cbind_header_values[HEADER_METHOD].len, CBIND_HEADER_EXTRA_BYTES);
    fixed->header_value_bytes_3 = core_at_most_u8(cbind_header_values[HEADER_TOOL].len, CBIND_HEADER_EXTRA_BYTES);
}

static void cbind_copy_base_tail(const cbind_config *cfg, const cbind_req_rooms *rooms, unsigned char *tail) {
    unsigned char *cursor = cbind_append(tail, "POST", REQUEST_METHOD_BYTES);
    cursor = cbind_append(cursor, cfg->host, cfg->host_bytes);
    cursor = cbind_append(cursor, rooms->path_room, rooms->path_len);
    cursor = cbind_append(cursor, "application/json", REQUEST_TYPE_BYTES);
    cursor = cbind_append(cursor, rooms->auth_room, rooms->auth_len);
    cursor = cbind_append(cursor, rooms->body_room, rooms->body_len);
    for (size_t index = 0u; index < CBIND_HEADER_COUNT; index++)
        cursor = cbind_append(cursor, cbind_header_names[index].ptr, cbind_header_names[index].len);
    for (size_t index = 0u; index < CBIND_HEADER_COUNT; index++)
        cursor = cbind_append(cursor, cbind_header_values[index].ptr, cbind_header_values[index].len);
}

static bool cbind_pack_blob_req(const cbind_req_ctx *ctx, const cbind_req_rooms *rooms, cbind_req_out *built) {
    const cbind_config *cfg = &ctx->state->config;
    size_t total = REQUEST_METHOD_BYTES + REQUEST_TYPE_BYTES + (size_t)cfg->host_bytes + rooms->path_len + rooms->auth_len + rooms->body_len +
                   CBIND_HEADER_EXTRA_BYTES;
    if (built->tail == NULL || total > built->tail_cap || total > CBIND_REQ_TAIL_MAX) return false;
    built->fixed = (outcall_request_headers){
        .starts = ctx->event->starts, .go_seq = ctx->head->seq, .start_by_us = ctx->event->start_by_us,
        .deadline_us = ctx->event->deadline_us, .answer_max = OUTCALL_ANSWER_MAX, .method_bytes = REQUEST_METHOD_BYTES,
        .budget_ms = ctx->event->budget_ms <= OUTCALL_BUDGET_MAX_MS ? ctx->event->budget_ms : OUTCALL_BUDGET_MAX_MS,
        .host_bytes = cfg->host_bytes, .path_bytes = core_at_most_u16(rooms->path_len, CBIND_REQ_PATH_MAX), .type_bytes = REQUEST_TYPE_BYTES,
        .auth_bytes = core_at_most_u16(rooms->auth_len, CBIND_REQ_AUTH_MAX), .body_bytes = rooms->body_len, .to_blob = 1u};
    cbind_init_headers(&built->fixed);
    built->tail_bytes = cbind_u32_of(total);
    cbind_copy_base_tail(cfg, rooms, built->tail);
    return true;
}

uint8_t cbind_build_blob_req(const cbind_req_ctx *ctx, cbind_req_out *built) {
    cbind_req_rooms rooms = {
        .json_room = ctx->scratch, .path_room = ctx->scratch + CBIND_REQ_JSON_MAX,
        .auth_room = ctx->scratch + CBIND_REQ_JSON_MAX + CBIND_REQ_PATH_MAX,
        .body_room = ctx->scratch + CBIND_REQ_JSON_MAX + CBIND_REQ_PATH_MAX + CBIND_REQ_AUTH_MAX};
    core_str_t path = {ctx->state->config.path, ctx->state->config.path_bytes};
    if (ctx->state->config.configured == 0u) return OUTCALL_OUTCOME_NOT_CONFIGURED;
    if (ctx->state->has_job == 0u || ctx->state->phase != CBIND_PHASE_FETCHING) return OUTCALL_OUTCOME_REFUSED;
    if (path.len == 0u) path = core_str_from_cstr("/mcp");
    if (!cbind_write_blob_body(ctx->state, ctx->event->call, rooms.json_room, &rooms.json_len)) {
        return OUTCALL_OUTCOME_REFUSED;
    }
    if (!cbind_wrap_lit(rooms.path_room, CBIND_REQ_PATH_MAX, path, &rooms.path_len)) return OUTCALL_OUTCOME_NOT_CONFIGURED;
    if (!cbind_wrap_auth(&ctx->state->config, rooms.auth_room, &rooms.auth_len)) return OUTCALL_OUTCOME_NOT_CONFIGURED;
    if (!cbind_wrap_lit(rooms.body_room, CBIND_REQ_BODY_MAX,
                        (core_str_t){(const char *)rooms.json_room, rooms.json_len}, &rooms.body_len)) {
        return OUTCALL_OUTCOME_REFUSED;
    }
    return cbind_pack_blob_req(ctx, &rooms, built) ? OUTCALL_OUTCOME_OK : OUTCALL_OUTCOME_REFUSED;
}
