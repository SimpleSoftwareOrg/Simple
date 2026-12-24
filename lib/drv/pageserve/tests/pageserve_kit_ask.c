#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/drv/pageserve/tests/pageserve_kit.h"
#include "lib/sim/hostsim/hostsim.h"

enum { STATUS_AT = 9, STATUS_DIGITS = 3, DECIMAL = 10, ROUNDS = 3, TOKEN_ROOM = 2048, TARGET_ROOM = 8192 };

static char said[PAGESERVE_KIT_LINES];
static core_buf_t lines;

void pageserve_kit_lines_reset(void) {
    memset(said, 0, sizeof said);
    (void)core_buf_init(&lines, said, sizeof said);
}

void pageserve_kit_say(void *context, bool error, core_str_t line) {
    (void)context;
    core_buf_put_str(&lines, core_str_from_cstr(error ? "E " : "I "));
    core_buf_put_str(&lines, line);
    core_buf_put_char(&lines, '\n');
}

const char *pageserve_kit_lines(void) {
    return core_buf_cstr(&lines);
}

const char *pageserve_kit_token(const char *name) {
    static char texts[4][TOKEN_ROOM];
    static uint32_t next;
    core_str_t token = hostsim_token(name);
    char *text = texts[next];
    if (token.len == 0 || token.len >= TOKEN_ROOM) return NULL;
    next = (next + 1u) % 4u;
    memcpy(text, token.ptr, token.len);
    text[token.len] = 0;
    return text;
}

pageserve_kit_ask pageserve_kit_get(const char *target) {
    return (pageserve_kit_ask){.method = "GET", .target = target, .origin = NULL, .fetch_site = "same-origin",
                               .token = pageserve_kit_token("page01"), .extra = NULL, .host = "pages.example.org"};
}

static void pageserve_kit_put_line(core_buf_t *text, const char *name, const char *value) {
    if (value == NULL) return;
    core_buf_put_str(text, core_str_from_cstr(name));
    core_buf_put_str(text, core_str_from_cstr(value));
    core_buf_put_str(text, core_str_from_cstr("\r\n"));
}

size_t pageserve_kit_write_ask(const pageserve_kit_ask *ask, char *out, size_t capacity) {
    core_buf_t text;
    if (!core_buf_init(&text, out, capacity)) return 0;
    core_buf_put_str(&text, core_str_from_cstr(ask->method));
    core_buf_put_char(&text, ' ');
    core_buf_put_str(&text, core_str_from_cstr(ask->target));
    core_buf_put_str(&text, core_str_from_cstr(" HTTP/1.1\r\n"));
    pageserve_kit_put_line(&text, "Host: ", ask->host);
    pageserve_kit_put_line(&text, "Origin: ", ask->origin);
    pageserve_kit_put_line(&text, "Sec-Fetch-Site: ", ask->fetch_site);
    pageserve_kit_put_line(&text, "Cf-Access-Jwt-Assertion: ", ask->token);
    if (ask->extra != NULL) core_buf_put_str(&text, core_str_from_cstr(ask->extra));
    core_buf_put_str(&text, core_str_from_cstr("\r\n"));
    return core_buf_overflow(&text) ? 0 : core_buf_len(&text);
}

pageserve_kit_client *pageserve_kit_send(const pageserve_kit_ask *ask) {
    static char built[PAGESERVE_KIT_GIVEN];
    size_t len = pageserve_kit_write_ask(ask, built, sizeof built);
    return len == 0 ? NULL : pageserve_kit_connect(built, len);
}

uint32_t pageserve_kit_status(const pageserve_kit_client *client) {
    uint32_t status = 0;
    if (client == NULL || client->out_len < STATUS_AT + STATUS_DIGITS || memcmp(client->output, "HTTP/1.1 ", STATUS_AT) != 0) return 0;
    for (size_t index = STATUS_AT; index < STATUS_AT + STATUS_DIGITS; index++) {
        unsigned char code = (unsigned char)client->output[index];
        if (code < '0' || code > '9') return 0;
        status = status * DECIMAL + code - '0';
    }
    return status;
}

uint32_t pageserve_kit_told(const pageserve_kit_ask *ask) {
    pageserve_kit_client *client = pageserve_kit_send(ask);
    uint32_t status;
    if (client == NULL) return 0;
    pageserve_kit_turns(ROUNDS);
    client->gone = true;
    pageserve_kit_turns(1);
    status = client->closed ? pageserve_kit_status(client) : 0;
    pageserve_kit_net_forget();
    return status;
}

uint32_t pageserve_kit_told_target(const char *target) {
    pageserve_kit_ask ask = pageserve_kit_get(target);
    return pageserve_kit_told(&ask);
}

uint32_t pageserve_kit_told_look(const char *query) {
    static char target[TARGET_ROOM];
    core_buf_t text;
    if (!core_buf_init(&text, target, sizeof target)) return 0;
    core_buf_put_str(&text, core_str_from_cstr("/look?"));
    core_buf_put_str(&text, core_str_from_cstr(query));
    return core_buf_overflow(&text) ? 0 : pageserve_kit_told_target(core_buf_cstr(&text));
}

pageserve_kit_client *pageserve_kit_look(const char *address) {
    static char target[TARGET_ROOM];
    core_buf_t text;
    pageserve_kit_ask ask;
    if (!core_buf_init(&text, target, sizeof target)) return NULL;
    core_buf_put_str(&text, core_str_from_cstr("/look?wide=412&line=38&at="));
    core_buf_put_str(&text, core_str_from_cstr(address));
    ask = pageserve_kit_get(core_buf_cstr(&text));
    return pageserve_kit_send(&ask);
}

static bool pageserve_kit_split(const pageserve_kit_client *client, core_str_t *head, core_str_t *body) {
    core_str_t whole = {.ptr = client->output, .len = client->out_len};
    return core_str_split_once(whole, core_str_from_cstr("\r\n\r\n"), head, body);
}

core_str_t pageserve_kit_head(const pageserve_kit_client *client) {
    core_str_t head = {NULL, 0};
    core_str_t body;
    return pageserve_kit_split(client, &head, &body) ? head : (core_str_t){NULL, 0};
}

core_str_t pageserve_kit_body(const pageserve_kit_client *client) {
    core_str_t head;
    core_str_t body = {NULL, 0};
    return pageserve_kit_split(client, &head, &body) ? body : (core_str_t){NULL, 0};
}

bool pageserve_kit_body_is(const pageserve_kit_client *client, const char *text) {
    return core_str_eq(pageserve_kit_body(client), core_str_from_cstr(text));
}

bool pageserve_kit_says(const pageserve_kit_client *client, const char *text) {
    core_str_t whole = {.ptr = client->output, .len = client->out_len};
    return core_str_find(whole, core_str_from_cstr(text)) != CORE_NPOS;
}

uint32_t pageserve_kit_open_slots(void) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < PAGESERVE_CONNECTIONS; index++) {
        count += pageserve_kit_driver.slots[index].phase == PAGESERVE_FREE ? 0u : 1u;
    }
    return count;
}

bool pageserve_kit_slots_clean(void) {
    for (uint32_t index = 0; index < PAGESERVE_CONNECTIONS; index++) {
        const pageserve_slot *slot = &pageserve_kit_driver.slots[index];
        static const pageserve_slot nothing;
        if (slot->phase != PAGESERVE_FREE || slot->order != 0 || slot->email_len != 0) return false;
        if (memcmp(slot->email, nothing.email, sizeof slot->email) != 0) return false;
        if (memcmp(slot->head, nothing.head, sizeof slot->head) != 0) return false;
        if (memcmp(slot->text, nothing.text, sizeof slot->text) != 0) return false;
        if (memcmp(slot->target.address, nothing.target.address, sizeof slot->target.address) != 0) return false;
    }
    return true;
}
