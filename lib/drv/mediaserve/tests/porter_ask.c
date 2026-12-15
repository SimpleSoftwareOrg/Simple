#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/drv/mediaserve/tests/porter.h"

enum { HEAD_END_BYTES = 4, SEEDS = 7, LENGTH_BYTES = 24 };

porter_client *porter_ask(const mediakit_head *spec) {
    static unsigned char built[PORTER_HEAD_BYTES];
    size_t len = mediakit_build(spec, built, sizeof built);
    return len == 0 ? NULL : porter_connect(built, len);
}

static const char *length_text(size_t len) {
    static char text[LENGTH_BYTES];
    core_buf_t buf;
    (void)core_buf_init(&buf, text, sizeof text);
    core_buf_put_u64(&buf, len);
    return core_buf_cstr(&buf);
}

porter_client *porter_put(const char *target, const unsigned char *bytes, size_t len) {
    mediakit_head spec = mediakit_put(target, length_text(len));
    porter_client *client = porter_ask(&spec);
    if (client == NULL) return NULL;
    client->more = bytes;
    client->more_len = len;
    return client;
}

porter_client *porter_post(const char *target, const char *body) {
    size_t len = strlen(body);
    mediakit_head spec = mediakit_post(target, length_text(len));
    porter_client *client = porter_ask(&spec);
    if (client == NULL) return NULL;
    client->more = mediakit_bytes(body);
    client->more_len = len;
    return client;
}

porter_client *porter_get(const char *target, const char *extra) {
    mediakit_head spec = mediakit_get(target);
    spec.extra = extra;
    return porter_ask(&spec);
}

static size_t found_at(const porter_client *client, const char *text) {
    const unsigned char *out = porter_out(client);
    size_t len = strlen(text);
    for (size_t start = 0; start + len <= client->out_len; start++) {
        if (memcmp(out + start, text, len) == 0) return start;
    }
    return client->out_len;
}

bool porter_says(const porter_client *client, const char *text) {
    return client != NULL && found_at(client, text) < porter_body(client, NULL);
}

size_t porter_body(const porter_client *client, const unsigned char **body) {
    size_t start = found_at(client, "\r\n\r\n");
    if (body != NULL) *body = porter_out(client) + start + HEAD_END_BYTES;
    if (start == client->out_len) return 0;
    return body == NULL ? start + HEAD_END_BYTES : client->out_len - start - HEAD_END_BYTES;
}

bool porter_holds(const porter_client *client, uint32_t number, uint32_t first, uint32_t bytes) {
    static unsigned char whole[PORTER_OUT_BYTES];
    const unsigned char *body = NULL;
    const porter_item *item = &porter_items[number - 1u];
    for (uint32_t part = 0; part < item->parts; part++) {
        uint32_t start = part * UPLOAD_PART_BYTES;
        uint32_t rest = item->bytes - start;
        mediakit_fill(whole + start, rest < UPLOAD_PART_BYTES ? rest : UPLOAD_PART_BYTES, item->number * SEEDS + part);
    }
    return porter_body(client, &body) == bytes && memcmp(body, whole + first, bytes) == 0;
}
