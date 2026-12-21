#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/hooks/src/hooks_internal.h"

enum { HOOKS_DECIMAL_DIGITS = 20, HOOKS_DECIMAL_BASE = 10 };

typedef struct hooks_writer_t {
    uint8_t *out;
    size_t capacity;
    size_t used;
    bool overflow;
} hooks_writer_t;

typedef struct hooks_status_row_t {
    uint16_t status;
    const char *line;
    const char *body;
    bool retry_after;
} hooks_status_row_t;

static const hooks_status_row_t HOOKS_STATUS_ROWS[] = {
    {HOOKS_STATUS_OK, "HTTP/1.1 200 OK\r\n", "", false},
    {HOOKS_STATUS_BAD_REQUEST, "HTTP/1.1 400 Bad Request\r\n", "Bad Request\n", false},
    {HOOKS_STATUS_FORBIDDEN, "HTTP/1.1 403 Forbidden\r\n", "Forbidden\n", false},
    {HOOKS_STATUS_NOT_FOUND, "HTTP/1.1 404 Not Found\r\n", "Not Found\n", false},
    {HOOKS_STATUS_TOO_LARGE, "HTTP/1.1 413 Content Too Large\r\n", "Content Too Large\n", false},
    {HOOKS_STATUS_INTERNAL, "HTTP/1.1 500 Internal Server Error\r\n", "Internal Server Error\n", false},
    {HOOKS_STATUS_UNAVAILABLE, "HTTP/1.1 503 Service Unavailable\r\n", "Service Unavailable\n", true}};

static const char HOOKS_CONTENT_TYPE[] = "Content-Type: text/plain; charset=utf-8\r\n";
static const char HOOKS_LENGTH_PREFIX[] = "Content-Length: ";
static const char HOOKS_RETRY_LINE[] = "Retry-After: 2\r\n";
static const char HOOKS_CONNECTION_LINE[] = "Connection: close\r\n";
static const char HOOKS_LINE_END[] = "\r\n";
static const char HOOKS_DIGITS[] = "0123456789";

static void hooks_put_bytes(hooks_writer_t *writer, const void *bytes, size_t length) {
    if (writer->overflow) return;
    if (writer->capacity - writer->used < length) {
        writer->overflow = true;
        return;
    }
    if (length > 0) memcpy(writer->out + writer->used, bytes, length);
    writer->used += length;
}

static void hooks_put_text(hooks_writer_t *writer, const char *text) {
    hooks_put_bytes(writer, text, strlen(text));
}

static void hooks_put_decimal(hooks_writer_t *writer, uint64_t value) {
    char digits[HOOKS_DECIMAL_DIGITS + 1];
    size_t start = HOOKS_DECIMAL_DIGITS;
    uint64_t rest = value;
    digits[HOOKS_DECIMAL_DIGITS] = '\0';
    do {
        start--;
        digits[start] = HOOKS_DIGITS[rest % HOOKS_DECIMAL_BASE];
        rest /= HOOKS_DECIMAL_BASE;
    } while (rest != 0);
    hooks_put_text(writer, &digits[start]);
}

static const hooks_status_row_t *hooks_status_row(uint16_t status) {
    for (size_t index = 0; index < sizeof HOOKS_STATUS_ROWS / sizeof HOOKS_STATUS_ROWS[0]; index++) {
        if (HOOKS_STATUS_ROWS[index].status == status) return &HOOKS_STATUS_ROWS[index];
    }
    return NULL;
}

static bool hooks_stored_answer_ok(const hooks_answer_t *answer) {
    if (answer->status != HOOKS_STATUS_OK) return false;
    return answer->body.length == 0;
}

static bool hooks_challenge_answer_ok(const hooks_answer_t *answer) {
    if (answer->status != HOOKS_STATUS_OK) return false;
    if (answer->body.length > HOOKS_CHALLENGE_BYTES_MAX) return false;
    return hooks_bytes_valid(answer->body);
}

static bool hooks_refusal_answer_ok(const hooks_answer_t *answer) {
    const hooks_status_row_t *row = hooks_status_row(answer->status);
    if (row == NULL || answer->status == HOOKS_STATUS_OK) return false;
    return answer->body.length == 0;
}

static bool hooks_answer_valid(const hooks_answer_t *answer) {
    if (answer == NULL) return false;
    if (answer->kind == HOOKS_ANSWER_STORED) return hooks_stored_answer_ok(answer);
    if (answer->kind == HOOKS_ANSWER_CHALLENGE) return hooks_challenge_answer_ok(answer);
    if (answer->kind == HOOKS_ANSWER_REFUSAL) return hooks_refusal_answer_ok(answer);
    return false;
}

static size_t hooks_answer_body_length(const hooks_answer_t *answer, const hooks_status_row_t *row) {
    if (answer->kind == HOOKS_ANSWER_CHALLENGE) return answer->body.length;
    if (answer->kind == HOOKS_ANSWER_REFUSAL) return strlen(row->body);
    return 0;
}

static void hooks_write_headers(hooks_writer_t *writer, const hooks_status_row_t *row, size_t body_length) {
    hooks_put_text(writer, row->line);
    if (body_length > 0) hooks_put_text(writer, HOOKS_CONTENT_TYPE);
    hooks_put_text(writer, HOOKS_LENGTH_PREFIX);
    hooks_put_decimal(writer, body_length);
    hooks_put_text(writer, HOOKS_LINE_END);
    if (row->retry_after) hooks_put_text(writer, HOOKS_RETRY_LINE);
    hooks_put_text(writer, HOOKS_CONNECTION_LINE);
    hooks_put_text(writer, HOOKS_LINE_END);
}

static void hooks_write_body(hooks_writer_t *writer, const hooks_answer_t *answer, const hooks_status_row_t *row) {
    if (answer->kind == HOOKS_ANSWER_CHALLENGE) hooks_put_bytes(writer, answer->body.bytes, answer->body.length);
    if (answer->kind == HOOKS_ANSWER_REFUSAL) hooks_put_text(writer, row->body);
}

size_t hooks_answer_write(const hooks_answer_t *answer, uint8_t *out, size_t capacity) {
    hooks_writer_t writer = {out, capacity, 0, false};
    const hooks_status_row_t *row;
    size_t body_length;
    if (out == NULL || !hooks_answer_valid(answer)) return 0;
    row = hooks_status_row(answer->status);
    if (row == NULL) return 0;
    body_length = hooks_answer_body_length(answer, row);
    hooks_write_headers(&writer, row, body_length);
    hooks_write_body(&writer, answer, row);
    return writer.overflow ? 0 : writer.used;
}
