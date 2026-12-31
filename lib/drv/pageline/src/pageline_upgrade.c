#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/drv/pageline/src/pageline_internal.h"
#include "lib/fmt/claims/claims.h"

enum {
    PAGELINE_HEADER_COUNT = 6,
    PAGELINE_HDR_UPGRADE = 0,
    PAGELINE_HDR_CONNECTION = 1,
    PAGELINE_HDR_KEY = 2,
    PAGELINE_HDR_VERSION = 3,
    PAGELINE_HDR_ORIGIN = 4,
    PAGELINE_HDR_PROTOCOL = 5,
    PAGELINE_CRLF_BYTES = 2
};

typedef struct pageline_reason {
    uint16_t status;
    const char *text;
} pageline_reason;

typedef struct pageline_ws_headers {
    core_str_t values[PAGELINE_HEADER_COUNT];
    uint32_t counts[PAGELINE_HEADER_COUNT];
} pageline_ws_headers;

static const char PAGELINE_LIVE_PATH[] = "/live";
static const char PAGELINE_READING[] = "GET";
static const char PAGELINE_EXP_CLAIM[] = "exp";
static const char *const PAGELINE_WS_NAMES[PAGELINE_HEADER_COUNT] = {
    "upgrade", "connection", "sec-websocket-key", "sec-websocket-version", "origin", "sec-websocket-protocol"};

static const pageline_reason PAGELINE_REASONS[] = {
    {PAGELINE_HTTP_BAD, "HTTP/1.1 400 Bad Request\r\nContent-Type: text/plain\r\nContent-Length: 0\r\nConnection: close\r\n\r\n"},
    {PAGELINE_HTTP_UNAUTHORIZED, "HTTP/1.1 401 Unauthorized\r\nContent-Type: text/plain\r\nContent-Length: 0\r\nConnection: close\r\n\r\n"},
    {PAGELINE_HTTP_FORBIDDEN, "HTTP/1.1 403 Forbidden\r\nContent-Type: text/plain\r\nContent-Length: 0\r\nConnection: close\r\n\r\n"},
    {PAGELINE_HTTP_NOT_FOUND, "HTTP/1.1 404 Not Found\r\nContent-Type: text/plain\r\nContent-Length: 0\r\nConnection: close\r\n\r\n"},
    {PAGELINE_HTTP_METHOD, "HTTP/1.1 405 Method Not Allowed\r\nAllow: GET\r\nContent-Type: text/plain\r\nContent-Length: 0\r\nConnection: close\r\n\r\n"},
    {PAGELINE_HTTP_HEAD_TOO_LARGE,
     "HTTP/1.1 431 Request Header Fields Too Large\r\nContent-Type: text/plain\r\nContent-Length: 0\r\nConnection: close\r\n\r\n"},
    {PAGELINE_HTTP_UNAVAILABLE,
     "HTTP/1.1 503 Service Unavailable\r\nRetry-After: 2\r\nContent-Type: text/plain\r\nContent-Length: 0\r\nConnection: close\r\n\r\n"}};

static bool pageline_keys_ready(const signin_store *keys) {
    if (keys == NULL || keys->store.n_keys == 0 || keys->age_known != 1) return false;
    return keys->age_s < EDGETOKEN_KEYS_MAX_AGE_S;
}

static bool pageline_host_ours(const webhead_fields *fields, core_str_t origin) {
    const webhead_field *host = &fields->field[WEBHEAD_FIELD_HOST];
    return host->count == 1 && webhead_equal_folded(host->value, pageline_host_of(origin));
}

static void pageline_release_head(pageline *driver, uint32_t index) {
    if (driver->head_owner != index) return;
    pageline_wipe(driver->head_buf, sizeof driver->head_buf);
    pageline_wipe(driver->head_text, sizeof driver->head_text);
    driver->head_len = 0;
    driver->head_owner = PAGELINE_LINES;
}

static const char *pageline_reason_text(uint16_t status) {
    size_t count = sizeof PAGELINE_REASONS / sizeof PAGELINE_REASONS[0];
    for (size_t index = 0; index < count; index++) {
        if (PAGELINE_REASONS[index].status == status) return PAGELINE_REASONS[index].text;
    }
    return PAGELINE_REASONS[count - 1u].text;
}

static void pageline_refuse(pageline *driver, uint32_t index, uint16_t status) {
    pageline_slot *slot = &driver->slots[index];
    const char *text = pageline_reason_text(status);
    size_t len = strlen(text);
    pageline_release_head(driver, index);
    pageline_wipe(&driver->work, sizeof driver->work);
    if (len > sizeof slot->out_buf) {
        pageline_close(driver, index);
        return;
    }
    memcpy(slot->out_buf, text, len);
    slot->out_len = len;
    slot->out_sent = 0;
    slot->send_blocked = false;
    slot->phase = PAGELINE_REFUSE_SEND;
    slot->send_stall_ms = pageline_later(pageline_now(driver), PAGELINE_STALL_MS);
    pageline_pump_send(driver, index);
}

static void pageline_record_ws_header(const unsigned char *name, size_t name_len, core_str_t value, pageline_ws_headers *headers) {
    for (uint32_t index = 0; index < PAGELINE_HEADER_COUNT; index++) {
        if (!webhead_equal_folded((webhead_bytes){name, name_len}, core_str_from_cstr(PAGELINE_WS_NAMES[index]))) continue;
        if (headers->counts[index] == 0) headers->values[index] = value;
        headers->counts[index]++;
        return;
    }
}

static bool pageline_is_blank(unsigned char byte) {
    return byte == ' ' || byte == '\t';
}

static void pageline_scan_ws_line(const pageline *driver, size_t offset, size_t len, pageline_ws_headers *headers) {
    const unsigned char *line = driver->head_buf + offset;
    size_t colon = 0;
    size_t start;
    size_t stop = len;
    while (colon < len && line[colon] != ':') colon++;
    if (colon == 0 || colon >= len) return;
    start = colon + 1u;
    while (start < len && pageline_is_blank(line[start])) start++;
    while (stop > start && pageline_is_blank(line[stop - 1u])) stop--;
    pageline_record_ws_header(line, colon, (core_str_t){driver->head_text + offset + start, stop - start}, headers);
}

static bool pageline_extract_ws(const pageline *driver, size_t end, pageline_ws_headers *headers) {
    size_t position = 0;
    memset(headers, 0, sizeof *headers);
    while (position + 1u < end && driver->head_buf[position] != '\r') position++;
    position += PAGELINE_CRLF_BYTES;
    while (position < end) {
        size_t start = position;
        while (position + 1u < end && driver->head_buf[position] != '\r') position++;
        if (position == start) break;
        pageline_scan_ws_line(driver, start, position - start, headers);
        position += PAGELINE_CRLF_BYTES;
    }
    for (uint32_t index = 0; index < PAGELINE_HEADER_COUNT; index++) {
        if (headers->counts[index] > 1) return false;
    }
    return true;
}

static int64_t pageline_end_utc(int64_t exp_utc) {
    return exp_utc <= INT64_MAX - EDGETOKEN_SKEW_S ? exp_utc + EDGETOKEN_SKEW_S : INT64_MAX;
}

static bool pageline_read_exp(pageline *driver, const webhead_fields *fields, size_t head_bytes, int64_t *end_utc) {
    const webhead_bytes token_bytes = fields->field[WEBHEAD_FIELD_TOKEN].value;
    ptrdiff_t offset = token_bytes.bytes - driver->head_buf;
    core_str_t token;
    claims_query_t query;
    claims_scratch_t scratch = {driver->work.scratch, sizeof driver->work.scratch};
    int64_t exp_utc = 0;
    claims_rc_t parsed;
    if (offset < 0 || (size_t)offset > head_bytes || token_bytes.len > head_bytes - (size_t)offset) return false;
    token = (core_str_t){driver->head_text + (size_t)offset, token_bytes.len};
    query = (claims_query_t){token, CLAIMS_PAYLOAD, core_str_from_cstr(PAGELINE_EXP_CLAIM)};
    parsed = claims_i64(query, scratch, &exp_utc);
    pageline_wipe(&driver->work, sizeof driver->work);
    if (parsed != CLAIMS_OK) return false;
    *end_utc = pageline_end_utc(exp_utc);
    return true;
}

__attribute__((noinline)) static uint16_t pageline_check_signin(pageline *driver, pageline_slot *slot, const webhead_fields *fields,
                                                                size_t head_bytes) {
    const pageline_signin *signin = &driver->config.signin;
    webhead_signer signer = {.site = &signin->site, .keys = signin->keys(signin->context), .scratch = driver->work.scratch,
                             .scratch_cap = sizeof driver->work.scratch, .result = &driver->work.result};
    webhead_asked asked = {.reading = webhead_equal(fields->method, core_str_from_cstr(PAGELINE_READING)),
                           .page_itself = false,
                           .site_optional = false};
    webhead_person caller = {.email = slot->record.email, .email_cap = sizeof slot->record.email, .email_len = 0};
    uint16_t status;
    if (!evhost_is_open(driver->config.host) || !pageline_keys_ready(signer.keys)) return PAGELINE_HTTP_UNAVAILABLE;
    if (!pageline_wall(driver, &signer.now_utc)) return PAGELINE_HTTP_UNAVAILABLE;
    status = webhead_person_check(fields, &signer, &asked, &caller);
    if (status != 0) return status;
    if (!pageline_host_ours(fields, signin->site.origin) || caller.viewer || caller.email_len == 0) return PAGELINE_HTTP_FORBIDDEN;
    slot->record.email_len = caller.email_len;
    return pageline_read_exp(driver, fields, head_bytes, &slot->record.sign_in_end_utc) ? 0 : PAGELINE_HTTP_UNAUTHORIZED;
}

__attribute__((noinline)) static uint16_t pageline_check_handshake(pageline *driver, pageline_slot *slot, size_t head_bytes) {
    pageline_ws_headers headers;
    wsframe_request request;
    wsframe_handshake_rc result;
    if (!pageline_extract_ws(driver, head_bytes, &headers)) return PAGELINE_HTTP_BAD;
    request = (wsframe_request){.upgrade = headers.values[PAGELINE_HDR_UPGRADE],
                                .connection = headers.values[PAGELINE_HDR_CONNECTION],
                                .key = headers.values[PAGELINE_HDR_KEY],
                                .version = headers.values[PAGELINE_HDR_VERSION],
                                .origin = headers.values[PAGELINE_HDR_ORIGIN]};
    result = wsframe_handshake(&request, driver->config.signin.site.origin, slot->out_buf, sizeof slot->out_buf);
    if (result == WSFRAME_HANDSHAKE_BAD_ORIGIN) return PAGELINE_HTTP_FORBIDDEN;
    return result == WSFRAME_HANDSHAKE_OK ? 0 : PAGELINE_HTTP_BAD;
}

static uint16_t pageline_check_route_and_ws(pageline *driver, pageline_slot *slot, const webhead_fields *fields, size_t head_bytes) {
    core_str_t email;
    uint16_t status;
    if (!webhead_equal(fields->target, core_str_from_cstr(PAGELINE_LIVE_PATH))) return PAGELINE_HTTP_NOT_FOUND;
    if (!webhead_equal(fields->method, core_str_from_cstr(PAGELINE_READING))) return PAGELINE_HTTP_METHOD;
    if (fields->field[WEBHEAD_FIELD_LENGTH].count != 0) return PAGELINE_HTTP_BAD;
    status = pageline_check_handshake(driver, slot, head_bytes);
    if (status != 0) return status;
    email = (core_str_t){slot->record.email, slot->record.email_len};
    slot->record.person = pageline_ask_person(&driver->config.asks, email);
    return slot->record.person.standing == PAGELINE_KNOWN ? 0 : PAGELINE_HTTP_FORBIDDEN;
}

__attribute__((noinline)) static uint16_t pageline_validate_head(pageline *driver, pageline_slot *slot, size_t head_bytes) {
    webhead_fields fields;
    uint16_t status = webhead_scan(driver->head_buf, head_bytes, &fields);
    bool reading;
    if (status != 0) return status;
    reading = webhead_equal(fields.method, core_str_from_cstr(PAGELINE_READING));
    status = webhead_single_check(&fields, reading);
    if (status == 0) status = pageline_check_signin(driver, slot, &fields, head_bytes);
    if (status != 0) return status;
    return pageline_check_route_and_ws(driver, slot, &fields, head_bytes);
}

static void pageline_save_leftover(pageline *driver, pageline_slot *slot, size_t head_bytes) {
    size_t leftover = driver->head_len - head_bytes;
    uint16_t stored = 0;
    if (leftover == 0) return;
    if (!core_narrow_u16(leftover, &stored) || leftover > sizeof slot->in_buf) return;
    memcpy(slot->in_buf + (sizeof slot->in_buf - leftover), driver->head_buf + head_bytes, leftover);
    slot->raw_off = core_at_most_u16(sizeof slot->in_buf - leftover, UINT16_MAX);
    slot->raw_len = stored;
}

static void pageline_reject_no_room(pageline *driver, uint32_t index) {
    pageline_slot *slot = &driver->slots[index];
    slot->out_len += pageline_write_close_frame(PAGELINE_CLOSE_NO_ROOM, slot->out_buf + slot->out_len,
                                                sizeof slot->out_buf - slot->out_len);
    slot->close_code = PAGELINE_CLOSE_NO_ROOM;
    slot->phase = PAGELINE_CLOSING;
    pageline_pump_send(driver, index);
}

static void pageline_start_line(pageline *driver, uint32_t index, uint64_t now_ms) {
    pageline_slot *slot = &driver->slots[index];
    if (!wsframe_reader_init(&slot->reader, slot->in_buf, sizeof slot->in_buf)) {
        pageline_close(driver, index);
        return;
    }
    driver->next_order++;
    slot->record.order = driver->next_order;
    slot->greeting_deadline_ms = pageline_later(now_ms, PAGELINE_GREETING_MS);
    slot->last_heard_ms = now_ms;
    slot->last_sent_ms = now_ms;
    slot->rights_due_ms = pageline_later(now_ms, PAGELINE_RIGHTS_MS);
    slot->phase = PAGELINE_UPGRADE_SEND;
    pageline_pump_send(driver, index);
}

static void pageline_accept_upgrade(pageline *driver, uint32_t index, size_t head_bytes) {
    pageline_slot *slot = &driver->slots[index];
    uint64_t now_ms = pageline_now(driver);
    pageline_save_leftover(driver, slot, head_bytes);
    pageline_release_head(driver, index);
    slot->out_len = WSFRAME_HANDSHAKE_REPLY_BYTES;
    slot->out_sent = 0;
    slot->send_blocked = false;
    slot->send_stall_ms = pageline_later(now_ms, PAGELINE_STALL_MS);
    if (pageline_person_lines(driver, slot->record.person.number) >= PAGELINE_PER_PERSON) {
        pageline_evict_oldest(driver, slot->record.person.number, now_ms);
    }
    if (pageline_active_lines(driver) >= driver->max_lines) {
        pageline_reject_no_room(driver, index);
    } else {
        pageline_start_line(driver, index, now_ms);
    }
}

static bool pageline_finish_head(pageline *driver, uint32_t index) {
    pageline_slot *slot = &driver->slots[index];
    size_t head_bytes = 0;
    webhead_end_rc end = webhead_end(driver->head_buf, driver->head_len, &head_bytes);
    uint16_t status = PAGELINE_HTTP_HEAD_TOO_LARGE;
    if (end == WEBHEAD_END_MORE) return false;
    if (end == WEBHEAD_END_FOUND) {
        memcpy(driver->head_text, driver->head_buf, head_bytes);
        status = pageline_validate_head(driver, slot, head_bytes);
    }
    if (status != 0) {
        pageline_refuse(driver, index, status);
    } else {
        pageline_accept_upgrade(driver, index, head_bytes);
    }
    return true;
}

void pageline_take_head(pageline *driver, uint32_t index) {
    if (driver->head_owner != PAGELINE_LINES) return;
    driver->head_owner = index;
    driver->head_len = 0;
    driver->slots[index].phase = PAGELINE_HEAD;
}

void pageline_read_head(pageline *driver, uint32_t index) {
    pageline_slot *slot = &driver->slots[index];
    bool finished = false;
    while (!finished && slot->phase == PAGELINE_HEAD && driver->head_owner == index) {
        size_t got = 0;
        size_t room = sizeof driver->head_buf - driver->head_len;
        plis_rc_t received = plis_recv(driver->config.listener, index, (plis_room_t){driver->head_buf + driver->head_len, room}, &got);
        if (received == PLIS_AGAIN) return;
        if (received != PLIS_OK || got == 0 || got > room) {
            pageline_close(driver, index);
            return;
        }
        driver->head_len += got;
        finished = pageline_finish_head(driver, index);
    }
}
