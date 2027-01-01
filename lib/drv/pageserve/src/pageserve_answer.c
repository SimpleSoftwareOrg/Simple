#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/pageserve/src/pageserve_internal.h"

typedef struct pageserve_reason {
    uint16_t status;
    const char *line;
} pageserve_reason;

static const pageserve_reason PAGESERVE_REASONS[] = {
    {PAGESERVE_OK, "HTTP/1.1 200 OK\r\n"},
    {PAGESERVE_BAD_REQUEST, "HTTP/1.1 400 Bad Request\r\n"},
    {WEBHEAD_UNAUTHORIZED, "HTTP/1.1 401 Unauthorized\r\n"},
    {PAGESERVE_FORBIDDEN, "HTTP/1.1 403 Forbidden\r\n"},
    {PAGESERVE_NOT_FOUND, "HTTP/1.1 404 Not Found\r\n"},
    {PAGESERVE_METHOD, "HTTP/1.1 405 Method Not Allowed\r\nAllow: GET\r\n"},
    {WEBHEAD_TOO_LARGE, "HTTP/1.1 413 Content Too Large\r\n"},
    {WEBHEAD_MEDIA_TYPE, "HTTP/1.1 415 Unsupported Media Type\r\n"},
    {PAGESERVE_TOO_MANY, "HTTP/1.1 429 Too Many Requests\r\nRetry-After: 10\r\n"},
    {PAGESERVE_HEAD_TOO_LARGE, "HTTP/1.1 431 Request Header Fields Too Large\r\n"},
    {PAGESERVE_UNAVAILABLE, "HTTP/1.1 503 Service Unavailable\r\nRetry-After: 2\r\n"}};

static const char PAGESERVE_POLICY[] =
    "default-src 'none'; script-src 'self' 'wasm-unsafe-eval'; worker-src 'self'; connect-src 'self' blob:; img-src 'self'; "
    "style-src 'self' 'sha256-wWTPfh8lqGPmQYpjl/NBs/vuOlWkMcWNUo/aownqFNQ='; form-action 'none'; frame-ancestors 'none'; "
    "base-uri 'none'";

static const char PAGESERVE_SHIELD[] =
    "Referrer-Policy: no-referrer\r\n"
    "X-Content-Type-Options: nosniff\r\n"
    "Cross-Origin-Resource-Policy: same-origin\r\n"
    "Cross-Origin-Opener-Policy: same-origin\r\n"
    "Strict-Transport-Security: max-age=31536000\r\n"
    "Permissions-Policy: camera=(), microphone=(), geolocation=()\r\n"
    "Connection: close\r\n\r\n";

static const char PAGESERVE_ALONE[] = "Cross-Origin-Embedder-Policy: require-corp\r\n";
static const char PAGESERVE_NOT_KEPT[] = "\r\nCache-Control: no-store\r\n";
static const char PAGESERVE_KEPT[] = "\r\nCache-Control: private, max-age=31536000, immutable\r\n";
static const char PAGESERVE_JSON[] = "application/json";
static const char PAGESERVE_LINES[] = "text/plain; charset=utf-8";
static const char PAGESERVE_HTML[] = "text/html; charset=utf-8";
static const char PAGESERVE_NOTHING[] = "{}";
static const char PAGESERVE_UNKNOWN[] = "{\"outcome\":\"unknown\"}";
typedef struct pageserve_press_no {
    uint16_t reason;
    uint16_t status;
    const char *line;
    const char *body;
} pageserve_press_no;

static const pageserve_press_no PAGESERVE_PRESS_NOS[] = {
    {PAGESERVE_PRESS_FULL, PAGESERVE_UNAVAILABLE, "HTTP/1.1 503 Service Unavailable\r\nRetry-After: 1\r\n",
     "{\"outcome\":\"busy\",\"words\":\"One moment. Look at the page, and press again if it is still open.\"}"},
    {PAGESERVE_PRESS_STILL, PAGESERVE_CONFLICT, "HTTP/1.1 409 Conflict\r\nRetry-After: 1\r\n",
     "{\"outcome\":\"busy\",\"words\":\"One moment, the first is still running.\"}"},
    {PAGESERVE_PRESS_NO_SPACE, PAGESERVE_UNAVAILABLE, "HTTP/1.1 503 Service Unavailable\r\nRetry-After: 60\r\n",
     "{\"outcome\":\"busy\",\"words\":\"No press can be taken just now. Look at the page in a minute.\"}"},
    {PAGESERVE_METHOD, PAGESERVE_METHOD, "HTTP/1.1 405 Method Not Allowed\r\nAllow: POST\r\n", "{}"}};

static const char PAGESERVE_SIGNED_IN_PAGE[] =
    "<!doctype html>\n<html lang=\"en\">\n<meta charset=\"utf-8\">\n"
    "<meta name=\"viewport\" content=\"width=device-width, initial-scale=1\">\n"
    "<title>Signed in</title>\n<p>You are signed in. Go back to the other page.</p>\n</html>\n";

core_str_t pageserve_policy(void) {
    return (core_str_t){.ptr = PAGESERVE_POLICY, .len = sizeof PAGESERVE_POLICY - 1u};
}

static const char *pageserve_status_line(uint16_t status) {
    for (size_t index = 0; index < sizeof PAGESERVE_REASONS / sizeof PAGESERVE_REASONS[0]; index++) {
        if (PAGESERVE_REASONS[index].status == status) return PAGESERVE_REASONS[index].line;
    }
    return PAGESERVE_REASONS[sizeof PAGESERVE_REASONS / sizeof PAGESERVE_REASONS[0] - 1u].line;
}

static void pageserve_put(core_buf_t *lead, const char *text) {
    core_buf_put_str(lead, core_str_from_cstr(text));
}

static void pageserve_put_number(core_buf_t *lead, uint64_t number) {
    if (number == 0) return;
    pageserve_put(lead, "\r\nRequest-Number: ");
    core_buf_put_u64(lead, number);
}

static bool pageserve_lead_write(pageserve_slot *slot, const pageserve_reply *reply) {
    core_buf_t lead;
    if (!core_buf_init(&lead, slot->lead, sizeof slot->lead)) return false;
    pageserve_put(&lead, reply->status_line != NULL ? reply->status_line : pageserve_status_line(reply->status));
    pageserve_put(&lead, "Content-Type: ");
    pageserve_put(&lead, reply->type);
    pageserve_put(&lead, "\r\nContent-Length: ");
    core_buf_put_u64(&lead, reply->len);
    pageserve_put_number(&lead, slot->number);
    pageserve_put(&lead, "\r\nContent-Security-Policy: ");
    pageserve_put(&lead, PAGESERVE_POLICY);
    pageserve_put(&lead, reply->kept ? PAGESERVE_KEPT : PAGESERVE_NOT_KEPT);
    if (reply->alone) pageserve_put(&lead, PAGESERVE_ALONE);
    pageserve_put(&lead, PAGESERVE_SHIELD);
    slot->lead_len = core_buf_len(&lead);
    return !core_buf_overflow(&lead);
}

static void pageserve_begin_send(pageserve *driver, uint32_t index, const pageserve_reply *reply) {
    pageserve_slot *slot = &driver->slots[index];
    uint64_t now = pageserve_now(driver);
    pageserve_wipe(slot->head, sizeof slot->head);
    pageserve_press_free(driver, index);
    if (!pageserve_lead_write(slot, reply)) {
        pageserve_close(driver, index);
        return;
    }
    slot->rest = reply->bytes;
    slot->rest_len = reply->len;
    slot->lead_sent = 0;
    slot->phase = PAGESERVE_SENDING;
    slot->blocked = false;
    slot->drain = reply->status != PAGESERVE_OK;
    slot->deadline_ms = pageserve_later(now, PAGESERVE_STALL_MS);
    slot->until_ms = pageserve_later(now, PAGESERVE_ANSWER_MS);
}

void pageserve_refuse(pageserve *driver, uint32_t index, uint16_t status) {
    pageserve_reply reply = {.status = status, .kept = false, .type = PAGESERVE_JSON, .bytes = PAGESERVE_NOTHING,
                             .len = sizeof PAGESERVE_NOTHING - 1u};
    pageserve_begin_send(driver, index, &reply);
}

static const pageserve_press_no *pageserve_press_no_of(uint16_t reason) {
    for (size_t index = 0; index < sizeof PAGESERVE_PRESS_NOS / sizeof PAGESERVE_PRESS_NOS[0]; index++) {
        if (PAGESERVE_PRESS_NOS[index].reason == reason) return &PAGESERVE_PRESS_NOS[index];
    }
    return NULL;
}

void pageserve_refuse_press(pageserve *driver, uint32_t index, uint16_t reason) {
    const pageserve_press_no *said = pageserve_press_no_of(reason);
    pageserve_reply reply = {.status = reason, .kept = false, .type = PAGESERVE_JSON};
    if (said == NULL) {
        pageserve_refuse(driver, index, reason);
        return;
    }
    reply.status = said->status;
    reply.status_line = said->line;
    reply.bytes = said->body;
    reply.len = strlen(said->body);
    pageserve_begin_send(driver, index, &reply);
}

static void pageserve_answer_file(pageserve *driver, uint32_t index, const pageserve_place *place) {
    pageserve_reply reply = {.status = PAGESERVE_OK, .kept = place->kept, .alone = true, .type = place->file->type,
                             .bytes = place->file->bytes, .len = place->file->len};
    pageserve_begin_send(driver, index, &reply);
}

void pageserve_answer(pageserve *driver, uint32_t index, const pageserve_place *place) {
    pageserve_reply page = {.status = PAGESERVE_OK, .kept = false, .type = PAGESERVE_HTML, .bytes = driver->shell,
                            .len = driver->shell_len, .alone = driver->alone && place->route == PAGESERVE_ROUTE_SHELL};
    if (place->route == PAGESERVE_ROUTE_FILE) {
        pageserve_answer_file(driver, index, place);
        return;
    }
    if (place->route == PAGESERVE_ROUTE_SIGNED_IN) {
        page.bytes = PAGESERVE_SIGNED_IN_PAGE;
        page.len = sizeof PAGESERVE_SIGNED_IN_PAGE - 1u;
    }
    pageserve_begin_send(driver, index, &page);
}

void pageserve_answer_lines(pageserve *driver, uint32_t index) {
    const pageserve_slot *slot = &driver->slots[index];
    pageserve_reply lines = {.status = PAGESERVE_OK, .kept = false, .type = PAGESERVE_LINES, .bytes = slot->text,
                             .len = core_buf_len(&slot->lines)};
    pageserve_begin_send(driver, index, &lines);
}

void pageserve_answer_mark(pageserve *driver, uint32_t index) {
    pageserve_slot *slot = &driver->slots[index];
    core_buf_t text;
    if (!core_buf_init(&text, slot->text, sizeof slot->text)) {
        pageserve_refuse(driver, index, PAGESERVE_UNAVAILABLE);
        return;
    }
    pageserve_put(&text, "{\"mark\":");
    core_buf_put_u64(&text, slot->person.mark);
    pageserve_put(&text, "}");
    pageserve_reply answer = {.status = PAGESERVE_OK, .kept = false, .type = PAGESERVE_JSON, .bytes = slot->text, .len = core_buf_len(&text)};
    pageserve_begin_send(driver, index, &answer);
}

void pageserve_answer_press(pageserve *driver, uint32_t index) {
    const pageserve_slot *slot = &driver->slots[index];
    pageserve_reply answer = {.status = PAGESERVE_OK, .kept = false, .type = PAGESERVE_JSON, .bytes = slot->text,
                              .len = core_buf_len(&slot->lines)};
    pageserve_begin_send(driver, index, &answer);
}

void pageserve_answer_receipt(pageserve *driver, uint32_t index) {
    pageserve_reply taken = {.status = PAGESERVE_OK, .kept = false, .type = PAGESERVE_JSON, .bytes = PAGESERVE_NOTHING,
                             .len = sizeof PAGESERVE_NOTHING - 1u};
    pageserve_begin_send(driver, index, &taken);
}

void pageserve_press_unknown(pageserve *driver, uint32_t index) {
    pageserve_reply unknown = {.status = PAGESERVE_OK, .kept = false, .type = PAGESERVE_JSON, .bytes = PAGESERVE_UNKNOWN,
                               .len = sizeof PAGESERVE_UNKNOWN - 1u};
    pageserve_begin_send(driver, index, &unknown);
}

static plis_rc_t pageserve_send_some(pageserve *driver, uint32_t index) {
    pageserve_slot *slot = &driver->slots[index];
    bool leading = slot->lead_sent < slot->lead_len;
    const void *bytes = slot->rest;
    size_t len = leading ? slot->lead_len - slot->lead_sent : slot->rest_len;
    size_t taken = 0;
    plis_rc_t sent;
    if (leading) bytes = slot->lead + slot->lead_sent;
    sent = plis_send(driver->config.listener, index, (plis_bytes_t){bytes, len}, &taken);
    if (sent != PLIS_OK) return sent;
    if (taken == 0 || taken > len) return PLIS_NET;
    if (leading) {
        slot->lead_sent += taken;
    } else {
        slot->rest += taken;
        slot->rest_len -= taken;
    }
    slot->deadline_ms = pageserve_later(pageserve_now(driver), PAGESERVE_STALL_MS);
    return PLIS_OK;
}

static void pageserve_sent(pageserve *driver, uint32_t index) {
    pageserve_slot *slot = &driver->slots[index];
    if (!slot->drain || pageserve_discard_ended(driver, index) || !slot->signed_in) {
        pageserve_close(driver, index);
        return;
    }
    slot->phase = PAGESERVE_DRAINING;
    slot->deadline_ms = pageserve_later(pageserve_now(driver), PAGESERVE_DRAIN_MS);
}

void pageserve_send(pageserve *driver, uint32_t index) {
    pageserve_slot *slot = &driver->slots[index];
    plis_rc_t sent = PLIS_OK;
    while (sent == PLIS_OK && (slot->lead_sent < slot->lead_len || slot->rest_len > 0)) sent = pageserve_send_some(driver, index);
    slot->blocked = sent == PLIS_AGAIN;
    if (sent == PLIS_OK) {
        pageserve_sent(driver, index);
    } else if (sent != PLIS_AGAIN || !slot->signed_in || pageserve_now(driver) >= slot->until_ms) {
        pageserve_close(driver, index);
    }
}
