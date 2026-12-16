#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/drv/mediaserve/tests/porter.h"

enum { TARGET_BYTES = 64, BODY_BYTES = 128, STATUS_AT = 9, STATUS_DIGITS = 3, DECIMAL = 10, SEEDS = 7, TURNS = 12 };

unsigned char porter_content[PORTER_CONTENT_BYTES];

static uint32_t digits(const unsigned char *bytes, size_t len) {
    uint32_t value = 0;
    for (size_t index = 0; index < len && bytes[index] >= '0' && bytes[index] <= '9'; index++) {
        value = value * DECIMAL + (uint32_t)(bytes[index] - '0');
    }
    return value;
}

uint32_t porter_status(const porter_client *client) {
    if (client == NULL || client->out_len < STATUS_AT + STATUS_DIGITS) return 0;
    return digits(porter_out(client) + STATUS_AT, STATUS_DIGITS);
}

uint32_t porter_number(const porter_client *client, const char *name) {
    const unsigned char *body = NULL;
    size_t len = porter_body(client, &body);
    size_t wanted = strlen(name);
    for (size_t start = 0; start + wanted < len; start++) {
        if (memcmp(body + start, name, wanted) == 0) return digits(body + start + wanted, len - start - wanted);
    }
    return 0;
}

porter_client *porter_open(uint64_t bytes) {
    char storage[BODY_BYTES];
    core_buf_t body;
    (void)core_buf_init(&body, storage, sizeof storage);
    core_buf_put_str(&body, core_str_from_cstr("{\"kind\":\"image\",\"scope\":\"case\",\"case\":7,\"bytes\":"));
    core_buf_put_u64(&body, bytes);
    core_buf_put_char(&body, '}');
    return porter_settle_one(porter_post("/media/open", core_buf_cstr(&body)));
}

porter_client *porter_settle_one(porter_client *client) {
    return client != NULL && porter_settle(TURNS) ? client : NULL;
}

static const char *target(uint32_t upload, const char *rest, uint32_t part) {
    static char storage[TARGET_BYTES];
    core_buf_t text;
    (void)core_buf_init(&text, storage, sizeof storage);
    core_buf_put_str(&text, core_str_from_cstr("/media/"));
    core_buf_put_u64(&text, upload);
    core_buf_put_str(&text, core_str_from_cstr(rest));
    if (strcmp(rest, "/") == 0) core_buf_put_u64(&text, part);
    return core_buf_cstr(&text);
}

porter_client *porter_part(uint32_t upload, uint32_t part, size_t len) {
    return porter_settle_one(porter_put(target(upload, "/", part), porter_content + (size_t)part * UPLOAD_PART_BYTES, len));
}

porter_client *porter_done(uint32_t upload) {
    return porter_post(target(upload, "/done", 0), "{}");
}

uint32_t porter_loaded(uint32_t bytes, uint32_t seed) {
    static const unsigned char start[] = {0xFF, 0xD8, 0xFF, 0xE0};
    uint32_t upload;
    uint32_t sent = 0;
    for (uint32_t part = 0; part * UPLOAD_PART_BYTES < bytes; part++) {
        mediakit_fill(porter_content + (size_t)part * UPLOAD_PART_BYTES, UPLOAD_PART_BYTES, seed * SEEDS + part);
    }
    memcpy(porter_content, start, sizeof start);
    upload = porter_number(porter_open(bytes), "\"upload\":");
    for (uint32_t part = 0; sent < bytes; part++) {
        uint32_t len = bytes - sent < UPLOAD_PART_BYTES ? bytes - sent : UPLOAD_PART_BYTES;
        if (porter_status(porter_part(upload, part, len)) != MEDIA_STATUS_OK) return 0;
        sent += len;
    }
    return upload;
}
