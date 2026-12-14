#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/media/src/media_internal.h"

enum { DECIMAL_DIGITS_MAX = 20, DECIMAL_BASE = 10 };

typedef struct media_writer {
    unsigned char *out;
    size_t capacity;
    size_t used;
    bool overflow;
} media_writer;

typedef struct media_reason {
    uint16_t status;
    const char *line;
} media_reason;

static const media_reason REASONS[] = {
    {MEDIA_STATUS_OK, "HTTP/1.1 200 OK\r\n"},
    {MEDIA_STATUS_BAD_REQUEST, "HTTP/1.1 400 Bad Request\r\n"},
    {MEDIA_STATUS_UNAUTHORIZED, "HTTP/1.1 401 Unauthorized\r\n"},
    {MEDIA_STATUS_FORBIDDEN, "HTTP/1.1 403 Forbidden\r\n"},
    {MEDIA_STATUS_NOT_FOUND, "HTTP/1.1 404 Not Found\r\n"},
    {MEDIA_STATUS_METHOD, "HTTP/1.1 405 Method Not Allowed\r\n"},
    {MEDIA_STATUS_CONFLICT, "HTTP/1.1 409 Conflict\r\n"},
    {MEDIA_STATUS_LENGTH_REQUIRED, "HTTP/1.1 411 Length Required\r\n"},
    {MEDIA_STATUS_TOO_LARGE, "HTTP/1.1 413 Content Too Large\r\n"},
    {MEDIA_STATUS_MEDIA_TYPE, "HTTP/1.1 415 Unsupported Media Type\r\n"},
    {MEDIA_STATUS_HEAD_TOO_LARGE, "HTTP/1.1 431 Request Header Fields Too Large\r\n"},
    {MEDIA_STATUS_INTERNAL, "HTTP/1.1 500 Internal Server Error\r\n"},
    {MEDIA_STATUS_NO_ROOM, "HTTP/1.1 507 Insufficient Storage\r\n"}};

static const char *const MEDIA_TYPE_LINES[] = {
    [MEDIA_TYPE_UNKNOWN] = NULL,
    [MEDIA_TYPE_JPEG] = "Content-Type: image/jpeg\r\n",
    [MEDIA_TYPE_PNG] = "Content-Type: image/png\r\n",
    [MEDIA_TYPE_WEBP] = "Content-Type: image/webp\r\n",
    [MEDIA_TYPE_MP4] = "Content-Type: video/mp4\r\n",
    [MEDIA_TYPE_WEBM] = "Content-Type: video/webm\r\n"};

static const char *const ALLOW_LINES[] = {
    [MEDIA_METHOD_OTHER] = NULL,
    [MEDIA_METHOD_GET] = "Allow: GET\r\n",
    [MEDIA_METHOD_POST] = "Allow: POST\r\n",
    [MEDIA_METHOD_PUT] = "Allow: PUT\r\n"};

static const char COMMON_LINES[] = "X-Content-Type-Options: nosniff\r\n"
                                   "Cache-Control: private, no-store\r\n"
                                   "Cross-Origin-Resource-Policy: same-origin\r\n"
                                   "Referrer-Policy: no-referrer\r\n";
static const char PAGE_LINES[] = "Content-Type: text/html; charset=utf-8\r\n"
                                 "Content-Security-Policy: default-src 'self'; script-src 'self'; object-src 'none'; "
                                 "base-uri 'none'; frame-ancestors 'none'\r\n";
static const char SCRIPT_LINES[] = "Content-Type: text/javascript; charset=utf-8\r\n"
                                   "Content-Security-Policy: default-src 'none'; frame-ancestors 'none'\r\n";
static const char JSON_LINES[] = "Content-Type: application/json\r\n"
                                 "Content-Security-Policy: default-src 'none'; frame-ancestors 'none'\r\n";
static const char ERROR_LINES[] = "Content-Security-Policy: default-src 'none'; frame-ancestors 'none'\r\n";
static const char MEDIA_POLICY_LINE[] = "Content-Security-Policy: default-src 'none'; sandbox\r\n";
static const char INLINE_LINE[] = "Content-Disposition: inline\r\n";
static const char ATTACHMENT_LINE[] = "Content-Disposition: attachment\r\n";
static const char LENGTH_NAME[] = "Content-Length: ";
static const char LINE_END[] = "\r\n";
static const char KEEP_LINE[] = "Connection: keep-alive\r\n";
static const char CLOSE_LINE[] = "Connection: close\r\n";
static const char DECIMAL_DIGITS[] = "0123456789";

static void put_text(media_writer *writer, const char *text) {
    size_t len = strlen(text);
    if (writer->overflow || writer->capacity - writer->used < len) {
        writer->overflow = true;
        return;
    }
    memcpy(writer->out + writer->used, text, len);
    writer->used += len;
}

static void put_decimal(media_writer *writer, uint64_t value) {
    char digits[DECIMAL_DIGITS_MAX + 1];
    size_t start = DECIMAL_DIGITS_MAX;
    uint64_t rest = value;
    digits[DECIMAL_DIGITS_MAX] = '\0';
    do {
        start--;
        digits[start] = DECIMAL_DIGITS[rest % DECIMAL_BASE];
        rest /= DECIMAL_BASE;
    } while (rest != 0);
    put_text(writer, &digits[start]);
}

static const char *status_line(uint16_t status) {
    for (size_t index = 0; index < sizeof REASONS / sizeof REASONS[0]; index++) {
        if (REASONS[index].status == status) return REASONS[index].line;
    }
    return NULL;
}

static bool answer_valid(const media_answer *answer) {
    bool refusal = answer->kind == MEDIA_ANSWER_ERROR;
    if (answer->kind > MEDIA_ANSWER_ERROR || answer->type > MEDIA_TYPE_WEBM || answer->allow > MEDIA_METHOD_PUT) return false;
    if (status_line(answer->status) == NULL || refusal != (answer->status != MEDIA_STATUS_OK)) return false;
    if (refusal && answer->body_bytes != 0) return false;
    if ((answer->status == MEDIA_STATUS_METHOD) != (answer->allow != MEDIA_METHOD_OTHER)) return false;
    return (answer->kind == MEDIA_ANSWER_MEDIA) == (answer->type != MEDIA_TYPE_UNKNOWN);
}

static void put_kind_lines(media_writer *writer, const media_answer *answer) {
    if (answer->kind == MEDIA_ANSWER_PAGE) put_text(writer, PAGE_LINES);
    if (answer->kind == MEDIA_ANSWER_SCRIPT) put_text(writer, SCRIPT_LINES);
    if (answer->kind == MEDIA_ANSWER_JSON) put_text(writer, JSON_LINES);
    if (answer->kind == MEDIA_ANSWER_ERROR) put_text(writer, ERROR_LINES);
    if (answer->kind != MEDIA_ANSWER_MEDIA) return;
    put_text(writer, MEDIA_TYPE_LINES[answer->type]);
    put_text(writer, MEDIA_POLICY_LINE);
    put_text(writer, media_type_is_video(answer->type) ? ATTACHMENT_LINE : INLINE_LINE);
}

size_t media_answer_write(const media_answer *answer, unsigned char *out, size_t capacity) {
    media_writer writer = {.out = out, .capacity = capacity, .used = 0, .overflow = false};
    if (answer == NULL || out == NULL || !answer_valid(answer)) return 0;
    put_text(&writer, status_line(answer->status));
    put_kind_lines(&writer, answer);
    put_text(&writer, LENGTH_NAME);
    put_decimal(&writer, answer->body_bytes);
    put_text(&writer, LINE_END);
    put_text(&writer, COMMON_LINES);
    if (answer->allow != MEDIA_METHOD_OTHER) put_text(&writer, ALLOW_LINES[answer->allow]);
    put_text(&writer, answer->closing ? CLOSE_LINE : KEEP_LINE);
    put_text(&writer, LINE_END);
    return writer.overflow ? 0 : writer.used;
}
