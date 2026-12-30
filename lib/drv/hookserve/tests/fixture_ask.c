#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/hookserve/tests/fixture.h"
#include "lib/fmt/hmac/hmac.h"

enum { HEAD_CAP = FIXTURE_HEAD_BYTES, STATUS_AT = 9, STATUS_DIGITS = 3, DECIMAL = 10 };

typedef struct fixture_head_t {
    uint8_t *bytes;
    size_t len;
    size_t capacity;
    bool overflow;
} fixture_head_t;

static uint8_t fixture_head_storage[HEAD_CAP];

static void fixture_head_put(fixture_head_t *head, const void *bytes, size_t length) {
    if (head->overflow) return;
    if (head->capacity - head->len < length) {
        head->overflow = true;
        return;
    }
    if (length > 0) memcpy(head->bytes + head->len, bytes, length);
    head->len += length;
}

static void fixture_head_text(fixture_head_t *head, const char *text) {
    fixture_head_put(head, text, strlen(text));
}

static void fixture_head_number(fixture_head_t *head, uint64_t value) {
    static const uint8_t DIGITS[] = "0123456789";
    uint8_t digits[20];
    size_t start = sizeof digits;
    do {
        start--;
        digits[start] = DIGITS[value % DECIMAL];
        value /= DECIMAL;
    } while (value != 0);
    fixture_head_put(head, digits + start, sizeof digits - start);
}

static void fixture_head_begin(fixture_head_t *head, const char *method, const char *target) {
    head->bytes = fixture_head_storage;
    head->len = 0;
    head->capacity = sizeof fixture_head_storage;
    head->overflow = false;
    fixture_head_text(head, method);
    fixture_head_text(head, " ");
    fixture_head_text(head, target);
    fixture_head_text(head, " HTTP/1.1\r\n");
}

static void fixture_head_length(fixture_head_t *head, uint64_t length) {
    fixture_head_text(head, "Content-Length: ");
    fixture_head_number(head, length);
    fixture_head_text(head, "\r\n");
}

static void fixture_head_signature(fixture_head_t *head, const uint8_t *tag) {
    static const uint8_t HEX_DIGITS[] = "0123456789abcdef";
    fixture_head_text(head, "X-Hub-Signature-256: sha256=");
    for (size_t index = 0; index < 32; index++) {
        uint8_t pair[2];
        pair[0] = HEX_DIGITS[tag[index] >> 4];
        pair[1] = HEX_DIGITS[tag[index] & 15u];
        fixture_head_put(head, pair, sizeof pair);
    }
    fixture_head_text(head, "\r\n");
}

static void fixture_head_finish(fixture_head_t *head) {
    fixture_head_text(head, "\r\n");
}

fixture_client_t *hookserve_test_post(const char *target, hooks_bytes_t body, hooks_bytes_t secret) {
    uint8_t tag[32];
    fixture_head_t head;
    fixture_client_t *client;
    if (!hmac_sha256((hmac_bytes_t){secret.bytes, secret.length}, (hmac_bytes_t){body.bytes, body.length}, tag)) return NULL;
    fixture_head_begin(&head, "POST", target);
    fixture_head_length(&head, body.length);
    fixture_head_signature(&head, tag);
    fixture_head_finish(&head);
    if (head.overflow) return NULL;
    client = hookserve_test_connect(head.bytes, head.len);
    if (client != NULL) {
        client->more = body.bytes;
        client->more_len = body.length;
    }
    return client;
}

fixture_client_t *hookserve_test_post_partial(const char *target, size_t declared, const uint8_t *partial,
                                              size_t partial_length) {
    uint8_t zero_tag[32] = {0};
    fixture_head_t head;
    fixture_head_begin(&head, "POST", target);
    fixture_head_length(&head, declared);
    fixture_head_signature(&head, zero_tag);
    fixture_head_finish(&head);
    fixture_head_put(&head, partial, partial_length);
    if (head.overflow) return NULL;
    return hookserve_test_connect(head.bytes, head.len);
}

fixture_client_t *hookserve_test_get(const char *target) {
    fixture_head_t head;
    fixture_head_begin(&head, "GET", target);
    fixture_head_finish(&head);
    if (head.overflow) return NULL;
    return hookserve_test_connect(head.bytes, head.len);
}

static size_t fixture_found_at(const fixture_client_t *client, const char *text) {
    const uint8_t *out = client->output;
    size_t length = strlen(text);
    for (size_t start = 0; start + length <= client->out_len; start++) {
        if (memcmp(out + start, text, length) == 0) return start;
    }
    return client->out_len;
}

uint32_t hookserve_test_status(const fixture_client_t *client) {
    uint32_t value = 0;
    if (client == NULL || client->out_len < STATUS_AT + STATUS_DIGITS) return 0;
    for (size_t index = 0; index < STATUS_DIGITS; index++) {
        uint8_t digit = client->output[STATUS_AT + index];
        value = value * DECIMAL + (uint32_t)(digit - '0');
    }
    return value;
}

bool hookserve_test_says(const fixture_client_t *client, const char *text) {
    return client != NULL && fixture_found_at(client, text) < client->out_len;
}

size_t hookserve_test_body(const fixture_client_t *client, const uint8_t **body) {
    size_t start = fixture_found_at(client, "\r\n\r\n");
    if (body != NULL) *body = client->output + start + 4u;
    if (start == client->out_len) return 0;
    return body == NULL ? start + 4u : client->out_len - start - 4u;
}
