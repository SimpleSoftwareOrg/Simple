#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/media/src/media_internal.h"

_Static_assert((int)MEDIA_HEAD_BYTES_MAX == (int)WEBHEAD_BYTES_MAX, "one head limit");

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
    webhead_fields fields;
} media_check;

static const media_rule RULES[] = {
    [MEDIA_ROUTE_NONE] = {MEDIA_METHOD_OTHER, 0, false},       [MEDIA_ROUTE_PAGE] = {MEDIA_METHOD_GET, 0, false},
    [MEDIA_ROUTE_SCRIPT] = {MEDIA_METHOD_GET, 0, false},       [MEDIA_ROUTE_OPEN] = {MEDIA_METHOD_POST, MEDIA_JSON_BYTES_MAX, true},
    [MEDIA_ROUTE_PART] = {MEDIA_METHOD_PUT, MEDIA_PART_BYTES_MAX, false},
    [MEDIA_ROUTE_DONE] = {MEDIA_METHOD_POST, MEDIA_JSON_BYTES_MAX, true}, [MEDIA_ROUTE_ITEM] = {MEDIA_METHOD_GET, 0, false},
    [MEDIA_ROUTE_EXPORT] = {MEDIA_METHOD_GET, 0, false},       [MEDIA_ROUTE_ORIGINAL] = {MEDIA_METHOD_GET, 0, false}};

static const char JSON_TYPE[] = "application/json";
typedef struct media_method_word {
    media_method method;
    const char *word;
} media_method_word;

static const media_method_word METHOD_WORDS[] = {{MEDIA_METHOD_GET, "GET"}, {MEDIA_METHOD_POST, "POST"}, {MEDIA_METHOD_PUT, "PUT"}};

static media_method method_of(media_bytes word) {
    for (size_t index = 0; index < sizeof METHOD_WORDS / sizeof METHOD_WORDS[0]; index++) {
        if (webhead_equal(word, core_str_from_cstr(METHOD_WORDS[index].word))) return METHOD_WORDS[index].method;
    }
    return MEDIA_METHOD_OTHER;
}

static bool asks_for(const media_check *check, media_route route) {
    media_path path;
    return media_path_parse(check->fields.target.bytes, check->fields.target.len, &path) == route;
}

static uint16_t person_status(media_check *check, bool reading) {
    webhead_site site = {.origin = check->site->origin, .token = check->site->token};
    webhead_signer signer = {.site = &site, .keys = check->head->keys, .now_utc = check->head->now_utc, .scratch = check->work->scratch,
                             .scratch_cap = sizeof check->work->scratch, .result = &check->work->result};
    webhead_asked asked = {.reading = reading, .page_itself = asks_for(check, MEDIA_ROUTE_PAGE),
                           .site_optional = asks_for(check, MEDIA_ROUTE_ITEM)};
    webhead_person person = {.email = check->request->email, .email_cap = sizeof check->request->email, .email_len = 0};
    uint16_t status = webhead_person_check(&check->fields, &signer, &asked, &person);
    check->request->email_len = person.email_len;
    return status;
}

static uint16_t body_status(media_check *check, const media_rule *rule) {
    const webhead_field *length = &check->fields.field[WEBHEAD_FIELD_LENGTH];
    const webhead_field *type = &check->fields.field[WEBHEAD_FIELD_TYPE];
    uint16_t status;
    if (rule->length_max == 0 && length->count != 0) return MEDIA_STATUS_BAD_REQUEST;
    if (rule->length_max == 0) return 0;
    if (length->count == 0) return MEDIA_STATUS_LENGTH_REQUIRED;
    status = webhead_length_check(&check->fields, rule->length_max, false, &check->request->body_bytes);
    if (status != 0) return status;
    if (rule->json && (type->count == 0 || !webhead_equal_folded(type->value, core_str_from_cstr(JSON_TYPE)))) {
        return MEDIA_STATUS_MEDIA_TYPE;
    }
    return 0;
}

static media_range range_asked(const media_check *check) {
    const webhead_field *range = &check->fields.field[WEBHEAD_FIELD_RANGE];
    if (check->request->path.route != MEDIA_ROUTE_ITEM || range->count != 1) return (media_range){.form = MEDIA_RANGE_NONE};
    if (check->fields.field[WEBHEAD_FIELD_IF_RANGE].count != 0) return (media_range){.form = MEDIA_RANGE_NONE};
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
    uint16_t status = webhead_scan(check->head->bytes, check->request->head_bytes, &check->fields);
    bool reading;
    if (status != 0) return status;
    reading = method_of(check->fields.method) == MEDIA_METHOD_GET;
    status = webhead_single_check(&check->fields, reading);
    if (status != 0) return status;
    status = person_status(check, reading);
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
    webhead_end_rc end;
    uint16_t status;
    if (request == NULL) return MEDIA_HEAD_REFUSED;
    memset(request, 0, sizeof *request);
    if (!arguments_ok(site, head, work)) return refused(request, MEDIA_STATUS_INTERNAL);
    end = webhead_end(head->bytes, head->len, &request->head_bytes);
    if (end == WEBHEAD_END_MORE) return MEDIA_HEAD_NEED_MORE;
    if (end == WEBHEAD_END_OVERSIZE) return refused(request, MEDIA_STATUS_HEAD_TOO_LARGE);
    status = head_status(&check);
    webhead_wipe(head->bytes, request->head_bytes, &work->result);
    if (status != 0) return refused(request, status);
    request->status = MEDIA_STATUS_OK;
    return MEDIA_HEAD_ADMITTED;
}
