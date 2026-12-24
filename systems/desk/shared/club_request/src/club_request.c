#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/fmt/cred/cred.h"
#include "lib/fmt/url/url.h"
#include "systems/desk/shared/club_calls_parse/club_calls_parse.h"
#include "systems/desk/shared/club_request/club_request.h"

typedef struct club_request_part {
    unsigned char *bytes;
    uint32_t len;
} club_request_part;

typedef struct club_request_parts {
    club_request_part json;
    club_request_part path;
    club_request_part auth;
    club_request_part body;
} club_request_parts;

enum { CLUB_REQUEST_HEADERS = 3, CLUB_REQUEST_PLAIN_BYTES = 85, CLUB_REQUEST_HEX_ROOM = 64 };

static const core_str_t club_request_names[CLUB_REQUEST_HEADERS] = {
    {.ptr = "MCP-Protocol-Version", .len = 20u},
    {.ptr = "Mcp-Method", .len = 10u},
    {.ptr = "Mcp-Name", .len = 8u}
};

static const core_str_t club_request_values[CLUB_REQUEST_HEADERS] = {
    {.ptr = "2026-07-28", .len = 10u},
    {.ptr = "tools/call", .len = 10u},
    {.ptr = "posting", .len = 7u}
};

void club_request_put_text(json_writer_t *writer, const char *key, core_str_t value) {
    json_w_key(writer, core_str_from_cstr(key));
    json_w_string(writer, value);
}

void club_request_put_number(json_writer_t *writer, const char *key, uint64_t value) {
    json_w_key(writer, core_str_from_cstr(key));
    json_w_u64(writer, value);
}

void club_request_put_hash(json_writer_t *writer, const char *key, const uint8_t *bytes, uint32_t count) {
    static const char digits[] = "0123456789abcdef";
    char hex[CLUB_REQUEST_HEX_ROOM];
    if (count > CLUB_REQUEST_HEX_ROOM / 2u) return;
    for (uint32_t index = 0u; index < count; index++) {
        hex[index * 2u] = digits[(bytes[index] >> 4u) & 15u];
        hex[index * 2u + 1u] = digits[bytes[index] & 15u];
    }
    club_request_put_text(writer, key, (core_str_t){hex, (size_t)count * 2u});
}

static void club_request_put_meta(json_writer_t *writer) {
    json_w_key(writer, core_str_from_cstr("_meta"));
    json_w_begin_object(writer);
    club_request_put_text(writer, "io.modelcontextprotocol/protocolVersion", core_str_from_cstr("2026-07-28"));
    json_w_key(writer, core_str_from_cstr("io.modelcontextprotocol/clientCapabilities"));
    json_w_begin_object(writer);
    json_w_end_object(writer);
    json_w_end_object(writer);
}

static void club_request_put_all(json_writer_t *writer, const club_request_call *call) {
    json_w_begin_object(writer);
    club_request_put_text(writer, "jsonrpc", core_str_from_cstr("2.0"));
    club_request_put_number(writer, "id", call->event->call == 0u ? 1u : call->event->call);
    club_request_put_text(writer, "method", core_str_from_cstr("tools/call"));
    json_w_key(writer, core_str_from_cstr("params"));
    json_w_begin_object(writer);
    club_request_put_text(writer, "name", core_str_from_cstr("posting"));
    json_w_key(writer, core_str_from_cstr("arguments"));
    json_w_begin_object(writer);
    call->write_args(writer, call->context);
    json_w_end_object(writer);
    club_request_put_meta(writer);
    json_w_end_object(writer);
    json_w_end_object(writer);
}

static bool club_request_json(const club_request_call *call, club_request_part *json) {
    core_buf_t buf;
    json_writer_t writer;
    if (!core_buf_init(&buf, (char *)json->bytes, call->json_most) || !json_w_init(&writer, &buf)) return false;
    club_request_put_all(&writer, call);
    if (!json_w_done(&writer) || core_buf_len(&buf) > call->json_most) return false;
    json->len = club_calls_u32_of(core_buf_len(&buf));
    return true;
}

static bool club_request_wrap(club_request_part *part, uint32_t room, core_str_t text) {
    core_buf_t buf;
    cred_writer writer = {0};
    if (!core_buf_init(&buf, (char *)part->bytes, room)) return false;
    writer.out = &buf;
    cred_put_literal(&writer, text);
    if (core_buf_overflow(&buf) || writer.depth != 0u || core_buf_len(&buf) > room) return false;
    part->len = club_calls_u32_of(core_buf_len(&buf));
    return true;
}

static bool club_request_name_byte_ok(unsigned char byte) {
    if ((byte >= 'A' && byte <= 'Z') || (byte >= 'a' && byte <= 'z')) return true;
    return (byte >= '0' && byte <= '9') || byte == '_' || byte == '-' || byte == '.';
}

bool club_request_secret_name_ok(core_str_t name) {
    if (name.ptr == NULL || name.len == 0u || name.len > CLUB_REQUEST_SECRET_MOST) return false;
    for (size_t index = 0u; index < name.len; index++) {
        if (!club_request_name_byte_ok((unsigned char)name.ptr[index])) return false;
    }
    return true;
}

bool club_request_path_ok(core_str_t path) {
    if (path.ptr == NULL || path.len == 0u || path.len > CLUB_REQUEST_PATH_MOST || path.ptr[0] != '/') return false;
    for (size_t index = 0u; index < path.len; index++) {
        if (http_url_byte_bad((unsigned char)path.ptr[index])) return false;
    }
    return true;
}

static bool club_request_auth(core_str_t name, club_request_part *auth) {
    core_buf_t buf;
    cred_writer writer = {0};
    if (name.len == 0u) name = core_str_from_cstr("DESK_CLUB_TOKEN");
    if (!club_request_secret_name_ok(name) || !core_buf_init(&buf, (char *)auth->bytes, CLUB_REQUEST_AUTH_ROOM)) return false;
    writer.out = &buf;
    cred_open(&writer, CRED_GROUP, 0u);
    cred_put_literal(&writer, core_str_from_cstr("Bearer "));
    cred_put_name(&writer, CRED_SECRET, name);
    cred_close(&writer);
    if (core_buf_overflow(&buf) || writer.depth != 0u || core_buf_len(&buf) > CLUB_REQUEST_AUTH_ROOM) return false;
    auth->len = club_calls_u32_of(core_buf_len(&buf));
    return true;
}

static unsigned char *club_request_append(unsigned char *into, const void *bytes, size_t len) {
    if (len > 0u) memcpy(into, bytes, len);
    return into + len;
}

static void club_request_copy(const club_request_call *call, const club_request_parts *parts, unsigned char *tail) {
    unsigned char *cursor = club_request_append(tail, "POST", 4u);
    cursor = club_request_append(cursor, call->host.ptr, call->host.len);
    cursor = club_request_append(cursor, parts->path.bytes, parts->path.len);
    cursor = club_request_append(cursor, "application/json", 16u);
    cursor = club_request_append(cursor, parts->auth.bytes, parts->auth.len);
    cursor = club_request_append(cursor, parts->body.bytes, parts->body.len);
    for (size_t index = 0u; index < CLUB_REQUEST_HEADERS; index++) {
        cursor = club_request_append(cursor, club_request_names[index].ptr, club_request_names[index].len);
    }
    for (size_t index = 0u; index < CLUB_REQUEST_HEADERS; index++) {
        cursor = club_request_append(cursor, club_request_values[index].ptr, club_request_values[index].len);
    }
}

static outcall_request_headers club_request_fixed(const club_request_call *call, const club_request_parts *parts) {
    const outcall_go *event = call->event;
    return (outcall_request_headers){
        .starts = event->starts, .go_seq = call->go_seq, .start_by_us = event->start_by_us, .deadline_us = event->deadline_us,
        .budget_ms = event->budget_ms <= OUTCALL_BUDGET_MAX_MS ? event->budget_ms : OUTCALL_BUDGET_MAX_MS,
        .answer_max = OUTCALL_ANSWER_MAX, .method_bytes = 4u, .host_bytes = club_calls_u16_of(club_calls_u32_of(call->host.len)),
        .path_bytes = club_calls_u16_of(parts->path.len), .type_bytes = 16u, .auth_bytes = club_calls_u16_of(parts->auth.len),
        .body_bytes = parts->body.len, .to_blob = call->to_blob, .header_count = CLUB_REQUEST_HEADERS,
        .header_name_bytes_1 = 20u, .header_name_bytes_2 = 10u, .header_name_bytes_3 = 8u,
        .header_value_bytes_1 = 10u, .header_value_bytes_2 = 10u, .header_value_bytes_3 = 7u};
}

static bool club_request_pack(const club_request_call *call, const club_request_parts *parts, club_request_built *built) {
    size_t total = CLUB_REQUEST_PLAIN_BYTES + call->host.len + parts->path.len + parts->auth.len + parts->body.len;
    if (built->tail == NULL || total > built->tail_cap || total > call->tail_most) return false;
    built->fixed = club_request_fixed(call, parts);
    built->tail_bytes = club_calls_u32_of(total);
    club_request_copy(call, parts, built->tail);
    return true;
}

uint32_t club_request_build(const club_request_call *call, unsigned char *room, club_request_built *built) {
    unsigned char *path_room = room + call->json_most;
    unsigned char *auth_room = path_room + CLUB_REQUEST_PATH_ROOM;
    club_request_parts parts = {.json = {room, 0u}, .path = {path_room, 0u}, .auth = {auth_room, 0u},
                                .body = {auth_room + CLUB_REQUEST_AUTH_ROOM, 0u}};
    core_str_t path = call->path.len == 0u ? core_str_from_cstr("/mcp") : call->path;
    if (!club_request_json(call, &parts.json)) return OUTCALL_OUTCOME_REFUSED;
    if (!club_request_path_ok(path) || !club_request_wrap(&parts.path, CLUB_REQUEST_PATH_ROOM, path) ||
        !club_request_auth(call->secret_name, &parts.auth)) return OUTCALL_OUTCOME_NOT_CONFIGURED;
    if (!club_request_wrap(&parts.body, call->json_most + CLUB_REQUEST_WRAP_BYTES,
                           (core_str_t){(const char *)parts.json.bytes, parts.json.len})) return OUTCALL_OUTCOME_REFUSED;
    return club_request_pack(call, &parts, built) ? OUTCALL_OUTCOME_OK : OUTCALL_OUTCOME_REFUSED;
}
