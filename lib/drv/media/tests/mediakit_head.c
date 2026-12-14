#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/media/tests/mediakit.h"

typedef struct mediakit_writer {
    unsigned char *out;
    size_t capacity;
    size_t used;
    bool overflow;
} mediakit_writer;

static const char JSON_TYPE[] = "application/json";
static const char SAME_ORIGIN[] = "same-origin";

static media_work work;
static unsigned char copy[MEDIAKIT_HEAD_ROOM];

const unsigned char *mediakit_bytes(const char *text) {
    const unsigned char *bytes = NULL;
    memcpy(&bytes, &text, sizeof bytes);
    return bytes;
}

static void put(mediakit_writer *writer, const char *text) {
    size_t len = strlen(text);
    if (writer->overflow || writer->capacity - writer->used < len) {
        writer->overflow = true;
        return;
    }
    memcpy(writer->out + writer->used, text, len);
    writer->used += len;
}

static void put_line(mediakit_writer *writer, const char *name, const char *value) {
    if (value == NULL) return;
    put(writer, name);
    put(writer, value);
    put(writer, "\r\n");
}

mediakit_head mediakit_get(const char *target) {
    return (mediakit_head){.method = "GET", .target = target, .origin = mediakit_origin, .fetch_site = SAME_ORIGIN,
                           .token = mediakit_email_token, .type = NULL, .length = NULL, .extra = NULL};
}

mediakit_head mediakit_post(const char *target, const char *length) {
    mediakit_head spec = mediakit_get(target);
    spec.method = "POST";
    spec.type = JSON_TYPE;
    spec.length = length;
    return spec;
}

mediakit_head mediakit_put(const char *target, const char *length) {
    mediakit_head spec = mediakit_get(target);
    spec.method = "PUT";
    spec.length = length;
    return spec;
}

size_t mediakit_build(const mediakit_head *spec, unsigned char *out, size_t capacity) {
    mediakit_writer writer = {.out = out, .capacity = capacity, .used = 0, .overflow = false};
    put(&writer, spec->method);
    put(&writer, " ");
    put(&writer, spec->target);
    put(&writer, " HTTP/1.1\r\nHost: media.example.com\r\n");
    put_line(&writer, "Origin: ", spec->origin);
    put_line(&writer, "Sec-Fetch-Site: ", spec->fetch_site);
    put_line(&writer, "Cf-Access-Jwt-Assertion: ", spec->token);
    put_line(&writer, "Content-Type: ", spec->type);
    put_line(&writer, "Content-Length: ", spec->length);
    if (spec->extra != NULL) put(&writer, spec->extra);
    put(&writer, "\r\n");
    return writer.overflow ? 0 : writer.used;
}

media_head_rc mediakit_check_bytes(const unsigned char *bytes, size_t len, int64_t now_utc, media_request *request) {
    media_head head = {.bytes = copy, .len = len, .keys = mediakit_keys(), .now_utc = now_utc};
    if (len > sizeof copy) return MEDIA_HEAD_REFUSED;
    memcpy(copy, bytes, len);
    return media_head_check(mediakit_site(), &head, &work, request);
}

media_head_rc mediakit_check(const mediakit_head *spec, media_request *request) {
    static unsigned char built[MEDIAKIT_HEAD_ROOM];
    size_t len = mediakit_build(spec, built, sizeof built);
    return mediakit_check_bytes(built, len, MEDIAKIT_NOW, request);
}

uint16_t mediakit_status(const mediakit_head *spec) {
    media_request request;
    if (mediakit_check(spec, &request) == MEDIA_HEAD_NEED_MORE) return 0;
    return request.status;
}
