#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/media/src/media_internal.h"

enum { DECIMAL_BASE = 10, TERMINATOR_BYTES = 4 };

typedef struct media_rule {
    media_method method;
    size_t length_max;
    bool json;
} media_rule;

typedef struct media_check {
    const media_site *site;
    const media_head *head;
    media_work *work;
    media_request *request;
    media_fields fields;
} media_check;

static const media_rule RULES[] = {
    [MEDIA_ROUTE_NONE] = {MEDIA_METHOD_OTHER, 0, false},       [MEDIA_ROUTE_PAGE] = {MEDIA_METHOD_GET, 0, false},
    [MEDIA_ROUTE_SCRIPT] = {MEDIA_METHOD_GET, 0, false},       [MEDIA_ROUTE_OPEN] = {MEDIA_METHOD_POST, MEDIA_JSON_BYTES_MAX, true},
    [MEDIA_ROUTE_PART] = {MEDIA_METHOD_PUT, MEDIA_PART_BYTES_MAX, false},
    [MEDIA_ROUTE_DONE] = {MEDIA_METHOD_POST, MEDIA_JSON_BYTES_MAX, true}, [MEDIA_ROUTE_ITEM] = {MEDIA_METHOD_GET, 0, false},
    [MEDIA_ROUTE_EXPORT] = {MEDIA_METHOD_GET, 0, false},       [MEDIA_ROUTE_ORIGINAL] = {MEDIA_METHOD_GET, 0, false}};

static const char TERMINATOR[] = "\r\n\r\n";
static const char SAME_ORIGIN[] = "same-origin";
static const char TYPED_ADDRESS[] = "none";
static const char SAME_SITE[] = "same-site";
static const char OTHER_SITE[] = "cross-site";
static const char JSON_TYPE[] = "application/json";
typedef struct media_method_word {
    media_method method;
    const char *word;
} media_method_word;

static const media_method_word METHOD_WORDS[] = {{MEDIA_METHOD_GET, "GET"}, {MEDIA_METHOD_POST, "POST"}, {MEDIA_METHOD_PUT, "PUT"}};

static bool head_end(const unsigned char *bytes, size_t len, size_t *end) {
    size_t limit = len < MEDIA_HEAD_BYTES_MAX ? len : MEDIA_HEAD_BYTES_MAX;
    for (size_t index = TERMINATOR_BYTES; index <= limit; index++) {
        if (memcmp(bytes + index - TERMINATOR_BYTES, TERMINATOR, TERMINATOR_BYTES) != 0) continue;
        *end = index;
        return true;
    }
    return false;
}

static core_str_t text_of(media_bytes bytes) {
    core_str_t text = {.ptr = NULL, .len = bytes.len};
    memcpy(&text.ptr, &bytes.bytes, sizeof text.ptr);
    return text;
}

static media_method method_of(media_bytes word) {
    for (size_t index = 0; index < sizeof METHOD_WORDS / sizeof METHOD_WORDS[0]; index++) {
        if (media_bytes_equal(word, core_str_from_cstr(METHOD_WORDS[index].word))) return METHOD_WORDS[index].method;
    }
    return MEDIA_METHOD_OTHER;
}

static bool fields_single(const media_fields *fields, bool reading) {
    if (fields->field[MEDIA_FIELD_TRANSFER].count != 0 || fields->field[MEDIA_FIELD_EXPECT].count != 0) return false;
    for (uint32_t index = 0; index < MEDIA_FIELD_COUNT; index++) {
        if (reading && index == MEDIA_FIELD_FETCH_SITE) continue;
        if (index == MEDIA_FIELD_RANGE || index == MEDIA_FIELD_IF_RANGE) continue;
        if (fields->field[index].count > 1) return false;
    }
    return true;
}

static bool asks_for(const media_check *check, media_route route) {
    media_path path;
    return media_path_parse(check->fields.target.bytes, check->fields.target.len, &path) == route;
}

static bool from_elsewhere(media_bytes fetch_site) {
    return media_bytes_equal(fetch_site, core_str_from_cstr(SAME_SITE)) || media_bytes_equal(fetch_site, core_str_from_cstr(OTHER_SITE));
}

static bool reading_origin_ok(const media_check *check) {
    const media_field *origin = &check->fields.field[MEDIA_FIELD_ORIGIN];
    const media_field *fetch_site = &check->fields.field[MEDIA_FIELD_FETCH_SITE];
    if (fetch_site->count > 1) return false;
    if (origin->count != 0 && !media_bytes_equal(origin->value, check->site->origin)) return false;
    if (fetch_site->count == 0) return asks_for(check, MEDIA_ROUTE_ITEM);
    if (media_bytes_equal(fetch_site->value, core_str_from_cstr(SAME_ORIGIN))) return true;
    if (media_bytes_equal(fetch_site->value, core_str_from_cstr(TYPED_ADDRESS))) return true;
    return from_elsewhere(fetch_site->value) && asks_for(check, MEDIA_ROUTE_PAGE);
}

static bool same_origin(const media_check *check, bool reading) {
    const media_field *origin = &check->fields.field[MEDIA_FIELD_ORIGIN];
    const media_field *fetch_site = &check->fields.field[MEDIA_FIELD_FETCH_SITE];
    if (reading) return reading_origin_ok(check);
    if (origin->count == 0 || fetch_site->count == 0) return false;
    if (!media_bytes_equal(origin->value, check->site->origin)) return false;
    return media_bytes_equal(fetch_site->value, core_str_from_cstr(SAME_ORIGIN));
}

static uint16_t token_status(media_check *check) {
    const media_field *token = &check->fields.field[MEDIA_FIELD_TOKEN];
    edgetoken_result_t *result = &check->work->result;
    edgetoken_input_t input;
    if (token->count == 0) return MEDIA_STATUS_UNAUTHORIZED;
    input = (edgetoken_input_t){
        .token = text_of(token->value), .keys = check->head->keys, .config = &check->site->token, .now_utc = check->head->now_utc};
    if (edgetoken_run(&input, check->work->scratch, sizeof check->work->scratch, result) != EDGETOKEN_OK) {
        return MEDIA_STATUS_UNAUTHORIZED;
    }
    if (result->identity != EDGETOKEN_IDENTITY_EMAIL || result->email_len >= EDGETOKEN_EMAIL_BYTES) return MEDIA_STATUS_FORBIDDEN;
    memcpy(check->request->email, result->email, result->email_len);
    check->request->email_len = result->email_len;
    return 0;
}

static uint16_t length_status(media_bytes value, size_t length_max, size_t *length) {
    size_t total = 0;
    if (value.len == 0 || value.bytes[0] == '0') return MEDIA_STATUS_BAD_REQUEST;
    for (size_t index = 0; index < value.len; index++) {
        size_t code = value.bytes[index];
        if (code < '0' || code > '9') return MEDIA_STATUS_BAD_REQUEST;
        if (total <= length_max) total = total * DECIMAL_BASE + (code - '0');
    }
    if (total > length_max) return MEDIA_STATUS_TOO_LARGE;
    *length = total;
    return 0;
}

static uint16_t body_status(media_check *check, const media_rule *rule) {
    const media_field *length = &check->fields.field[MEDIA_FIELD_LENGTH];
    const media_field *type = &check->fields.field[MEDIA_FIELD_TYPE];
    uint16_t status;
    if (rule->length_max == 0 && length->count != 0) return MEDIA_STATUS_BAD_REQUEST;
    if (rule->length_max == 0) return 0;
    if (length->count == 0) return MEDIA_STATUS_LENGTH_REQUIRED;
    status = length_status(length->value, rule->length_max, &check->request->body_bytes);
    if (status != 0) return status;
    if (rule->json && (type->count == 0 || !media_bytes_equal_folded(type->value, core_str_from_cstr(JSON_TYPE)))) {
        return MEDIA_STATUS_MEDIA_TYPE;
    }
    return 0;
}

static media_range range_asked(const media_check *check) {
    const media_field *range = &check->fields.field[MEDIA_FIELD_RANGE];
    if (check->request->path.route != MEDIA_ROUTE_ITEM || range->count != 1) return (media_range){.form = MEDIA_RANGE_NONE};
    if (check->fields.field[MEDIA_FIELD_IF_RANGE].count != 0) return (media_range){.form = MEDIA_RANGE_NONE};
    return media_range_parse(range->value.bytes, range->value.len);
}

static uint16_t route_status(media_check *check) {
    media_request *request = check->request;
    media_route route = media_path_parse(check->fields.target.bytes, check->fields.target.len, &request->path);
    request->method = method_of(check->fields.method);
    if (route == MEDIA_ROUTE_NONE) return MEDIA_STATUS_NOT_FOUND;
    request->allow = RULES[route].method;
    if (request->method != request->allow) return MEDIA_STATUS_METHOD;
    request->range = range_asked(check);
    return body_status(check, &RULES[route]);
}

static uint16_t head_status(media_check *check) {
    uint16_t status = media_head_scan(check->head->bytes, check->request->head_bytes, &check->fields);
    bool reading;
    if (status != 0) return status;
    reading = method_of(check->fields.method) == MEDIA_METHOD_GET;
    if (!fields_single(&check->fields, reading)) return MEDIA_STATUS_BAD_REQUEST;
    if (!same_origin(check, reading)) return MEDIA_STATUS_FORBIDDEN;
    status = token_status(check);
    if (status != 0) return status;
    return route_status(check);
}

static bool arguments_ok(const media_site *site, const media_head *head, const media_work *work) {
    if (site == NULL || head == NULL || work == NULL || head->bytes == NULL) return false;
    if (site->origin.ptr == NULL || site->origin.len == 0) return false;
    return edgetoken_config_ok(&site->token);
}

static media_head_rc refused(media_request *request, uint16_t status) {
    media_request cleared = {.status = status, .allow = status == MEDIA_STATUS_METHOD ? request->allow : MEDIA_METHOD_OTHER};
    *request = cleared;
    return MEDIA_HEAD_REFUSED;
}

media_head_rc media_head_check(const media_site *site, media_head *head, media_work *work, media_request *request) {
    media_check check = {.site = site, .head = head, .work = work, .request = request};
    uint16_t status;
    if (request == NULL) return MEDIA_HEAD_REFUSED;
    memset(request, 0, sizeof *request);
    if (!arguments_ok(site, head, work)) return refused(request, MEDIA_STATUS_INTERNAL);
    if (!head_end(head->bytes, head->len, &request->head_bytes)) {
        if (head->len < MEDIA_HEAD_BYTES_MAX) return MEDIA_HEAD_NEED_MORE;
        memset(head->bytes, 0, head->len);
        return refused(request, MEDIA_STATUS_HEAD_TOO_LARGE);
    }
    status = head_status(&check);
    memset(head->bytes, 0, request->head_bytes);
    memset(&work->result, 0, sizeof work->result);
    if (status != 0) return refused(request, status);
    request->status = MEDIA_STATUS_OK;
    return MEDIA_HEAD_ADMITTED;
}
