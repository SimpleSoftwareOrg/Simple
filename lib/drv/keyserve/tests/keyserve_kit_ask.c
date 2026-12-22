#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/drv/keyserve/tests/keyserve_kit.h"

enum { STATUS_AT = 9, STATUS_DIGITS = 3, DECIMAL = 10, ROUNDS = 2 };

static const char SAME_ORIGIN[] = "same-origin";

keyserve_kit_ask keyserve_kit_get(const char *target) {
    return (keyserve_kit_ask){.method = "GET", .target = target, .origin = NULL, .fetch_site = SAME_ORIGIN,
                              .token = keyserve_kit_owner_token, .type = NULL, .length = NULL, .extra = NULL, .body = NULL, .run = NULL};
}

keyserve_kit_ask keyserve_kit_put(const char *target, const char *value) {
    keyserve_kit_ask ask = keyserve_kit_get(target);
    ask.method = "PUT";
    ask.origin = keyserve_kit_origin;
    ask.type = "text/plain";
    ask.body = value;
    return ask;
}

keyserve_kit_ask keyserve_kit_post(const char *target) {
    keyserve_kit_ask ask = keyserve_kit_put(target, "");
    ask.method = "POST";
    return ask;
}

static void keyserve_kit_put_line(core_buf_t *text, const char *name, const char *value) {
    if (value == NULL) return;
    core_buf_put_str(text, core_str_from_cstr(name));
    core_buf_put_str(text, core_str_from_cstr(value));
    core_buf_put_str(text, core_str_from_cstr("\r\n"));
}

static void keyserve_kit_put_length(core_buf_t *text, const keyserve_kit_ask *ask) {
    if (ask->length != NULL) {
        keyserve_kit_put_line(text, "Content-Length: ", ask->length);
    } else if (ask->body != NULL) {
        core_buf_put_str(text, core_str_from_cstr("Content-Length: "));
        core_buf_put_u64(text, strlen(ask->body));
        core_buf_put_str(text, core_str_from_cstr("\r\n"));
    }
}

static void keyserve_kit_put_target(core_buf_t *text, const keyserve_kit_ask *ask) {
    static const char front[] = "/keys/";
    const char *rest = ask->target + sizeof front - 1u;
    core_str_t target = core_str_from_cstr(ask->target);
    core_str_t run = {.ptr = keyserve_kit_driver.run, .len = sizeof keyserve_kit_driver.run};
    if (!core_str_starts_with(target, core_str_from_cstr(front)) || strchr("0123456789", rest[0]) == NULL || rest[0] == 0) {
        core_buf_put_str(text, target);
        return;
    }
    core_buf_put_str(text, core_str_from_cstr(front));
    core_buf_put_str(text, ask->run == NULL ? run : core_str_from_cstr(ask->run));
    core_buf_put_char(text, '/');
    core_buf_put_str(text, core_str_from_cstr(rest));
}

size_t keyserve_kit_write_ask(const keyserve_kit_ask *ask, char *out, size_t capacity) {
    core_buf_t text;
    if (!core_buf_init(&text, out, capacity)) return 0;
    core_buf_put_str(&text, core_str_from_cstr(ask->method));
    core_buf_put_char(&text, ' ');
    keyserve_kit_put_target(&text, ask);
    core_buf_put_str(&text, core_str_from_cstr(" HTTP/1.1\r\nHost: keys.example.com\r\n"));
    keyserve_kit_put_line(&text, "Origin: ", ask->origin);
    keyserve_kit_put_line(&text, "Sec-Fetch-Site: ", ask->fetch_site);
    keyserve_kit_put_line(&text, "Cf-Access-Jwt-Assertion: ", ask->token);
    keyserve_kit_put_line(&text, "Content-Type: ", ask->type);
    keyserve_kit_put_length(&text, ask);
    if (ask->extra != NULL) core_buf_put_str(&text, core_str_from_cstr(ask->extra));
    core_buf_put_str(&text, core_str_from_cstr("\r\n"));
    if (ask->body != NULL) core_buf_put_str(&text, core_str_from_cstr(ask->body));
    return core_buf_overflow(&text) ? 0 : core_buf_len(&text);
}

keyserve_kit_client *keyserve_kit_send(const keyserve_kit_ask *ask) {
    static char built[KEYSERVE_KIT_GIVEN];
    size_t len = keyserve_kit_write_ask(ask, built, sizeof built);
    keyserve_kit_client *client = len == 0 ? NULL : keyserve_kit_connect(built, len);
    memset(built, 0, sizeof built);
    return client;
}

uint32_t keyserve_kit_status(const keyserve_kit_client *client) {
    uint32_t status = 0;
    if (client == NULL || client->out_len < STATUS_AT + STATUS_DIGITS || memcmp(client->output, "HTTP/1.1 ", STATUS_AT) != 0) return 0;
    for (size_t index = STATUS_AT; index < STATUS_AT + STATUS_DIGITS; index++) {
        unsigned char code = (unsigned char)client->output[index];
        if (code < '0' || code > '9') return 0;
        status = status * DECIMAL + code - '0';
    }
    return status;
}

uint32_t keyserve_kit_told(const keyserve_kit_ask *ask) {
    keyserve_kit_client *client = keyserve_kit_send(ask);
    if (client == NULL || !keyserve_kit_settle(ROUNDS)) return 0;
    client->gone = true;
    if (!keyserve_kit_settle(1) || !client->closed) return 0;
    return keyserve_kit_status(client);
}

core_str_t keyserve_kit_body(const keyserve_kit_client *client) {
    core_str_t head;
    core_str_t body = {NULL, 0};
    core_str_t whole = {.ptr = client->output, .len = client->out_len};
    if (!core_str_split_once(whole, core_str_from_cstr("\r\n\r\n"), &head, &body)) return (core_str_t){NULL, 0};
    return body;
}

bool keyserve_kit_says(const keyserve_kit_client *client, const char *text) {
    core_str_t whole = {.ptr = client->output, .len = client->out_len};
    return core_str_find(whole, core_str_from_cstr(text)) != CORE_NPOS;
}
