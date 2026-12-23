#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/keyserve/src/keyserve_internal.h"

typedef struct keyserve_reason {
    uint16_t status;
    const char *line;
} keyserve_reason;

static const keyserve_reason KEYSERVE_REASONS[] = {
    {KEYSERVE_OK, "HTTP/1.1 200 OK\r\n"},
    {KEYSERVE_BAD_REQUEST, "HTTP/1.1 400 Bad Request\r\n"},
    {WEBHEAD_UNAUTHORIZED, "HTTP/1.1 401 Unauthorized\r\n"},
    {KEYSERVE_FORBIDDEN, "HTTP/1.1 403 Forbidden\r\n"},
    {KEYSERVE_NOT_FOUND, "HTTP/1.1 404 Not Found\r\n"},
    {KEYSERVE_METHOD, "HTTP/1.1 405 Method Not Allowed\r\n"},
    {KEYSERVE_CONFLICT, "HTTP/1.1 409 Conflict\r\n"},
    {KEYSERVE_LENGTH_REQUIRED, "HTTP/1.1 411 Length Required\r\n"},
    {KEYSERVE_TWIN, "HTTP/1.1 412 Precondition Failed\r\n"},
    {WEBHEAD_TOO_LARGE, "HTTP/1.1 413 Content Too Large\r\n"},
    {KEYSERVE_MEDIA_TYPE, "HTTP/1.1 415 Unsupported Media Type\r\n"},
    {KEYSERVE_WRONG_FORM, "HTTP/1.1 422 Unprocessable Content\r\n"},
    {KEYSERVE_TOO_MANY, "HTTP/1.1 429 Too Many Requests\r\nRetry-After: 60\r\n"},
    {KEYSERVE_HEAD_TOO_LARGE, "HTTP/1.1 431 Request Header Fields Too Large\r\n"},
    {KEYSERVE_UNAVAILABLE, "HTTP/1.1 503 Service Unavailable\r\nRetry-After: 2\r\n"}};

static const char *const KEYSERVE_TYPES[] = {[KEYSERVE_KIND_JSON] = "Content-Type: application/json\r\n",
                                             [KEYSERVE_KIND_PAGE] = "Content-Type: text/html; charset=utf-8\r\n",
                                             [KEYSERVE_KIND_SCRIPT] = "Content-Type: text/javascript; charset=utf-8\r\n",
                                             [KEYSERVE_KIND_STYLE] = "Content-Type: text/css; charset=utf-8\r\n",
                                             [KEYSERVE_KIND_LINES] = "Content-Type: application/jsonl\r\n"};

static const char KEYSERVE_SHIELD[] =
    "Content-Security-Policy: default-src 'none'; script-src 'self' 'wasm-unsafe-eval'; worker-src 'self'; connect-src 'self' blob:; "
    "style-src 'self' 'sha256-wWTPfh8lqGPmQYpjl/NBs/vuOlWkMcWNUo/aownqFNQ='; form-action 'none'; frame-ancestors 'none'; base-uri 'none'\r\n"
    "Cache-Control: no-store\r\n"
    "Referrer-Policy: no-referrer\r\n"
    "X-Content-Type-Options: nosniff\r\n"
    "Cross-Origin-Resource-Policy: same-origin\r\n"
    "Connection: close\r\n";

static const char KEYSERVE_NOTHING[] = "{}";
static const char KEYSERVE_UNKNOWN[] = "{\"unknown\":true}";

static const char *keyserve_status_line(uint16_t status) {
    for (size_t index = 0; index < sizeof KEYSERVE_REASONS / sizeof KEYSERVE_REASONS[0]; index++) {
        if (KEYSERVE_REASONS[index].status == status) return KEYSERVE_REASONS[index].line;
    }
    return KEYSERVE_REASONS[sizeof KEYSERVE_REASONS / sizeof KEYSERVE_REASONS[0] - 1u].line;
}

static void keyserve_put(core_buf_t *lead, const char *text) {
    core_buf_put_str(lead, core_str_from_cstr(text));
}

static void keyserve_put_allow(core_buf_t *lead, keyserve_route route) {
    keyserve_put(lead, "Allow: ");
    keyserve_put(lead, keyserve_method_of(route));
    keyserve_put(lead, "\r\n");
}

static bool keyserve_lead_write(keyserve_slot *slot, uint16_t status, keyserve_kind kind) {
    core_buf_t lead;
    if (!core_buf_init(&lead, slot->lead, sizeof slot->lead)) return false;
    keyserve_put(&lead, keyserve_status_line(status));
    keyserve_put(&lead, KEYSERVE_TYPES[kind]);
    keyserve_put(&lead, "Content-Length: ");
    core_buf_put_u64(&lead, slot->rest_len);
    keyserve_put(&lead, "\r\n");
    if (status == KEYSERVE_METHOD) keyserve_put_allow(&lead, slot->address.route);
    keyserve_put(&lead, KEYSERVE_SHIELD);
    keyserve_put(&lead, "\r\n");
    slot->lead_len = core_buf_len(&lead);
    return !core_buf_overflow(&lead);
}

static void keyserve_begin_send(keyserve *driver, uint32_t index, uint16_t status, keyserve_kind kind) {
    keyserve_slot *slot = &driver->slots[index];
    uint64_t now = keyserve_now(driver);
    keyserve_wipe(slot->head, sizeof slot->head);
    if (!keyserve_lead_write(slot, status, kind)) {
        keyserve_close(driver, index);
        return;
    }
    slot->lead_sent = 0;
    slot->phase = KEYSERVE_SENDING;
    slot->blocked = false;
    slot->drain = status != KEYSERVE_OK;
    slot->deadline_ms = keyserve_later(now, KEYSERVE_STALL_MS);
    slot->until_ms = keyserve_later(now, KEYSERVE_ANSWER_MS);
}

void keyserve_refuse(keyserve *driver, uint32_t index, uint16_t status) {
    keyserve_slot *slot = &driver->slots[index];
    slot->rest = slot->unsure ? KEYSERVE_UNKNOWN : KEYSERVE_NOTHING;
    slot->rest_len = (slot->unsure ? sizeof KEYSERVE_UNKNOWN : sizeof KEYSERVE_NOTHING) - 1u;
    keyserve_begin_send(driver, index, status, KEYSERVE_KIND_JSON);
}

static void keyserve_static(keyserve *driver, uint32_t index, const keyserve_text *text, keyserve_kind kind) {
    keyserve_slot *slot = &driver->slots[index];
    memcpy(&slot->rest, &text->bytes, sizeof slot->rest);
    slot->rest_len = text->len;
    keyserve_begin_send(driver, index, KEYSERVE_OK, kind);
}

static void keyserve_send_text(keyserve *driver, uint32_t index, const core_buf_t *text, keyserve_kind kind) {
    keyserve_slot *slot = &driver->slots[index];
    slot->rest = slot->text;
    slot->rest_len = core_buf_len(text);
    keyserve_begin_send(driver, index, KEYSERVE_OK, kind);
}

static void keyserve_json(keyserve *driver, uint32_t index) {
    keyserve_slot *slot = &driver->slots[index];
    core_buf_t text;
    bool listed = slot->address.route == KEYSERVE_ROUTE_LIST;
    bool written = core_buf_init(&text, slot->text, sizeof slot->text);
    if (written) written = listed ? keyserve_list_write(driver, slot, &text) : keyserve_row_write(driver, slot, &text);
    if (!written) {
        keyserve_refuse(driver, index, KEYSERVE_UNAVAILABLE);
        return;
    }
    keyserve_send_text(driver, index, &text, KEYSERVE_KIND_JSON);
}

static void keyserve_lines(keyserve *driver, uint32_t index) {
    keyserve_slot *slot = &driver->slots[index];
    core_buf_t text;
    if (driver->config.screen.write == NULL) {
        keyserve_refuse(driver, index, KEYSERVE_NOT_FOUND);
        return;
    }
    if (!core_buf_init(&text, slot->text, sizeof slot->text) || !keyserve_view_write(driver, slot, &text)) {
        keyserve_refuse(driver, index, KEYSERVE_UNAVAILABLE);
        return;
    }
    keyserve_send_text(driver, index, &text, KEYSERVE_KIND_LINES);
}

static void keyserve_shell(keyserve *driver, uint32_t index) {
    const keyserve_text *shell = &driver->config.shell;
    if (shell->bytes == NULL || shell->len == 0) {
        keyserve_refuse(driver, index, KEYSERVE_NOT_FOUND);
        return;
    }
    keyserve_static(driver, index, shell, KEYSERVE_KIND_SCRIPT);
}

static void keyserve_data(keyserve *driver, uint32_t index) {
    keyserve_route route = driver->slots[index].address.route;
    if (route == KEYSERVE_ROUTE_SCREEN || route == KEYSERVE_ROUTE_SCREEN_AGAIN) {
        keyserve_lines(driver, index);
    } else {
        keyserve_json(driver, index);
    }
}

void keyserve_answer(keyserve *driver, uint32_t index) {
    switch (driver->slots[index].address.route) {
    case KEYSERVE_ROUTE_PAGE:
        keyserve_static(driver, index, &driver->config.page, KEYSERVE_KIND_PAGE);
        break;
    case KEYSERVE_ROUTE_SCRIPT:
        keyserve_static(driver, index, &driver->config.script, KEYSERVE_KIND_SCRIPT);
        break;
    case KEYSERVE_ROUTE_STYLE:
        keyserve_static(driver, index, &driver->config.style, KEYSERVE_KIND_STYLE);
        break;
    case KEYSERVE_ROUTE_SHELL:
        keyserve_shell(driver, index);
        break;
    default:
        keyserve_data(driver, index);
        break;
    }
}

static plis_rc_t keyserve_send_some(keyserve *driver, uint32_t index) {
    keyserve_slot *slot = &driver->slots[index];
    bool leading = slot->lead_sent < slot->lead_len;
    const char *bytes = leading ? slot->lead + slot->lead_sent : slot->rest;
    size_t len = leading ? slot->lead_len - slot->lead_sent : slot->rest_len;
    size_t taken = 0;
    plis_rc_t sent = plis_send(driver->config.listener, index, bytes, len, &taken);
    if (sent != PLIS_OK) return sent;
    if (taken == 0 || taken > len) return PLIS_NET;
    if (leading) {
        slot->lead_sent += taken;
    } else {
        slot->rest += taken;
        slot->rest_len -= taken;
    }
    slot->deadline_ms = keyserve_later(keyserve_now(driver), KEYSERVE_STALL_MS);
    return PLIS_OK;
}

static void keyserve_sent(keyserve *driver, uint32_t index) {
    keyserve_slot *slot = &driver->slots[index];
    if (slot->drain && slot->person == 0) (void)keyserve_discard_ended(driver, index);
    if (!slot->drain || slot->person == 0) {
        keyserve_close(driver, index);
        return;
    }
    slot->phase = KEYSERVE_DRAINING;
    slot->deadline_ms = keyserve_later(keyserve_now(driver), KEYSERVE_DRAIN_MS);
}

void keyserve_send(keyserve *driver, uint32_t index) {
    keyserve_slot *slot = &driver->slots[index];
    plis_rc_t sent = PLIS_OK;
    while (sent == PLIS_OK && (slot->lead_sent < slot->lead_len || slot->rest_len > 0)) sent = keyserve_send_some(driver, index);
    slot->blocked = sent == PLIS_AGAIN;
    if (sent == PLIS_OK) {
        keyserve_sent(driver, index);
    } else if (sent != PLIS_AGAIN || slot->person == 0 || keyserve_now(driver) >= slot->until_ms) {
        keyserve_close(driver, index);
    }
}
