#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/drv/media/tests/mediakit.h"

enum { ROOM = 3 * MEDIA_HEAD_BYTES_MAX, SHAPES = 4, TERMINATOR_BYTES = 4 };

typedef struct fuzz_buffer {
    unsigned char bytes[ROOM];
    size_t len;
} fuzz_buffer;

static fuzz_buffer input;
static fuzz_buffer kept;
static media_work work;
static char lines[MEDIAKIT_HEAD_ROOM];
static const uint16_t STATUSES[] = {400, 401, 403, 404, 405, 411, 413, 415, 431};

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static void add(const void *bytes, size_t len) {
    size_t room = ROOM - input.len;
    size_t taken = len < room ? len : room;
    memcpy(input.bytes + input.len, bytes, taken);
    input.len += taken;
}

static void add_text(const char *text) {
    add(text, strlen(text));
}

static void add_standard_lines(void) {
    strcpy(lines, "Origin: https://media.example.com\r\nSec-Fetch-Site: same-origin\r\nCf-Access-Jwt-Assertion: ");
    strcat(lines, mediakit_email_token);
    strcat(lines, "\r\n");
    add_text(lines);
}

static void shape_input(uint8_t shape, const uint8_t *data, size_t size) {
    input.len = 0;
    if (shape == 0) add(data, size);
    if (shape == 1) {
        add(data, size);
        add_standard_lines();
    }
    if (shape == 2) {
        add_text("PUT /media/1/0 HTTP/1.1\r\n");
        add_standard_lines();
        add(data, size);
    }
    if (shape == 3) {
        add_text("GET ");
        add(data, size);
        add_text(" HTTP/1.1\r\n");
        add_standard_lines();
    }
    if (shape != 0) add_text("\r\n");
}

static size_t head_end(void) {
    size_t limit = input.len < MEDIA_HEAD_BYTES_MAX ? input.len : MEDIA_HEAD_BYTES_MAX;
    for (size_t index = TERMINATOR_BYTES; index <= limit; index++) {
        if (memcmp(kept.bytes + index - TERMINATOR_BYTES, "\r\n\r\n", TERMINATOR_BYTES) == 0) return index;
    }
    return 0;
}

static bool known_status(uint16_t status) {
    for (size_t index = 0; index < sizeof STATUSES / sizeof STATUSES[0]; index++) {
        if (STATUSES[index] == status) return true;
    }
    return false;
}

static bool all_zero(const unsigned char *bytes, size_t len) {
    for (size_t index = 0; index < len; index++) {
        if (bytes[index] != 0) return false;
    }
    return true;
}

static void check_refused(const media_request *request) {
    require(known_status(request->status) && request->email_len == 0 && request->email[0] == 0);
    require(request->range.form == MEDIA_RANGE_NONE);
    require(request->status == 405 || request->allow == MEDIA_METHOD_OTHER);
}

static void check_admitted(const media_request *request, size_t end) {
    static const media_method methods[] = {MEDIA_METHOD_OTHER, MEDIA_METHOD_GET, MEDIA_METHOD_GET, MEDIA_METHOD_POST,
                                           MEDIA_METHOD_PUT,   MEDIA_METHOD_POST, MEDIA_METHOD_GET, MEDIA_METHOD_GET};
    require(request->status == 200 && request->path.route != MEDIA_ROUTE_NONE && request->path.route <= MEDIA_ROUTE_ORIGINAL);
    require(request->method == methods[request->path.route]);
    require(strcmp(request->email, mediakit_email) == 0 && request->email_len == strlen(mediakit_email));
    require(request->head_bytes <= MEDIA_HEAD_BYTES_MAX && request->head_bytes <= input.len);
    require(request->method != MEDIA_METHOD_GET ? request->body_bytes >= 1 : request->body_bytes == 0);
    require(request->path.route != MEDIA_ROUTE_PART || request->body_bytes <= MEDIA_PART_BYTES_MAX);
    require(request->method != MEDIA_METHOD_POST || request->body_bytes <= MEDIA_JSON_BYTES_MAX);
    require(request->range.form == MEDIA_RANGE_NONE || request->path.route == MEDIA_ROUTE_ITEM);
    require(request->head_bytes == end && request->allow == request->method);
}

static void check_wiped(size_t end) {
    static const edgetoken_result_t zero_result;
    size_t wiped = end == 0 ? input.len : end;
    require(all_zero(input.bytes, wiped));
    require(memcmp(input.bytes + wiped, kept.bytes + wiped, input.len - wiped) == 0);
    require(all_zero(work.scratch, sizeof work.scratch));
    require(memcmp(&work.result, &zero_result, sizeof zero_result) == 0);
}

static void check_outcome(media_head_rc outcome, const media_request *request) {
    size_t end = head_end();
    if (end == 0 && input.len < MEDIA_HEAD_BYTES_MAX) {
        require(outcome == MEDIA_HEAD_NEED_MORE && request->status == 0);
        require(memcmp(input.bytes, kept.bytes, input.len) == 0);
        return;
    }
    require(end != 0 || request->status == 431);
    require(outcome != MEDIA_HEAD_NEED_MORE);
    if (outcome == MEDIA_HEAD_ADMITTED) check_admitted(request, end);
    if (outcome == MEDIA_HEAD_REFUSED) check_refused(request);
    check_wiped(end);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    media_head head;
    media_request request;
    media_head_rc outcome;
    if (size == 0) return 0;
    shape_input(data[0] % SHAPES, data + 1, size - 1u);
    kept = input;
    head = (media_head){.bytes = input.bytes, .len = input.len, .keys = mediakit_keys(), .now_utc = MEDIAKIT_NOW};
    outcome = media_head_check(mediakit_site(), &head, &work, &request);
    check_outcome(outcome, &request);
    return 0;
}
