#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/hooks/src/hooks_internal.h"

enum { HOOKS_TERMINATOR_BYTES = 4, HOOKS_DECIMAL_BASE = 10 };

static const uint8_t HOOKS_TERMINATOR[] = "\r\n\r\n";
static const uint8_t HOOKS_GET_WORD[] = "GET";
static const uint8_t HOOKS_POST_WORD[] = "POST";

typedef struct hooks_target_t {
    hooks_bytes_t path;
    hooks_bytes_t query;
    bool has_query;
} hooks_target_t;

static bool hooks_head_end(const uint8_t *bytes, size_t length, size_t *end) {
    size_t limit = length < HOOKS_HEAD_BYTES_MAX ? length : HOOKS_HEAD_BYTES_MAX;
    for (size_t index = HOOKS_TERMINATOR_BYTES; index <= limit; index++) {
        if (memcmp(bytes + index - HOOKS_TERMINATOR_BYTES, HOOKS_TERMINATOR, HOOKS_TERMINATOR_BYTES) != 0) continue;
        *end = index;
        return true;
    }
    return false;
}

static bool hooks_path_matches(hooks_bytes_t path, hooks_bytes_t configured) {
    if (path.length != configured.length) return false;
    if (path.length == 0) return true;
    return memcmp(path.bytes, configured.bytes, path.length) == 0;
}

static bool hooks_method_is(hooks_bytes_t method, const uint8_t *word, size_t length) {
    if (method.length != length) return false;
    return memcmp(method.bytes, word, length) == 0;
}

static void hooks_split_target(hooks_bytes_t target, hooks_target_t *split) {
    size_t position = 0;
    while (position < target.length && target.bytes[position] != '?') position++;
    split->path = (hooks_bytes_t){target.bytes, position};
    split->has_query = position < target.length;
    split->query = (hooks_bytes_t){NULL, 0};
    if (split->has_query && position + 1 < target.length) {
        split->query = (hooks_bytes_t){target.bytes + position + 1, target.length - position - 1};
    }
}

static hooks_route_t hooks_delivery_route(const hooks_config_t *config, hooks_bytes_t path, bool has_query) {
    if (has_query) return HOOKS_ROUTE_NONE;
    if (hooks_path_matches(path, config->page_path)) return HOOKS_ROUTE_DELIVERY_PAGE;
    if (hooks_path_matches(path, config->instagram_path)) return HOOKS_ROUTE_DELIVERY_INSTAGRAM;
    return HOOKS_ROUTE_NONE;
}

static hooks_route_t hooks_handshake_route(const hooks_config_t *config, hooks_bytes_t path) {
    if (hooks_path_matches(path, config->page_path)) return HOOKS_ROUTE_HANDSHAKE_PAGE;
    if (hooks_path_matches(path, config->instagram_path)) return HOOKS_ROUTE_HANDSHAKE_INSTAGRAM;
    return HOOKS_ROUTE_NONE;
}

static uint16_t hooks_length_status(hooks_bytes_t value, size_t *length) {
    size_t total = 0;
    if (value.bytes == NULL || value.length == 0 || value.bytes[0] == '0') return HOOKS_STATUS_BAD_REQUEST;
    for (size_t index = 0; index < value.length; index++) {
        uint32_t code = value.bytes[index];
        if (code < '0' || code > '9') return HOOKS_STATUS_BAD_REQUEST;
        if (total <= HOOKS_BODY_BYTES_MAX) total = total * HOOKS_DECIMAL_BASE + (code - '0');
    }
    if (total > HOOKS_BODY_BYTES_MAX) return HOOKS_STATUS_TOO_LARGE;
    *length = total;
    return 0;
}

static uint16_t hooks_delivery_status(const hooks_fields_t *fields, hooks_request_t *request) {
    const hooks_field_t *transfer = &fields->field[HOOKS_FIELD_TRANSFER];
    const hooks_field_t *length = &fields->field[HOOKS_FIELD_LENGTH];
    const hooks_field_t *signature = &fields->field[HOOKS_FIELD_SIGNATURE];
    uint16_t status;
    if (transfer->count != 0) return HOOKS_STATUS_BAD_REQUEST;
    if (length->count != 1) return HOOKS_STATUS_BAD_REQUEST;
    status = hooks_length_status(length->value, &request->body_bytes);
    if (status != 0) return status;
    if (signature->count > 1) return HOOKS_STATUS_BAD_REQUEST;
    if (signature->count == 1) request->signature = signature->value;
    return 0;
}

static uint16_t hooks_handshake_status(const hooks_fields_t *fields) {
    if (fields->field[HOOKS_FIELD_TRANSFER].count != 0) return HOOKS_STATUS_BAD_REQUEST;
    if (fields->field[HOOKS_FIELD_LENGTH].count != 0) return HOOKS_STATUS_BAD_REQUEST;
    return 0;
}

static uint16_t hooks_delivery_request(const hooks_config_t *config, const hooks_fields_t *fields,
                                       const hooks_target_t *split, hooks_request_t *request) {
    request->route = hooks_delivery_route(config, split->path, split->has_query);
    if (request->route == HOOKS_ROUTE_NONE) return HOOKS_STATUS_NOT_FOUND;
    request->product = hooks_product_of(request->route);
    return hooks_delivery_status(fields, request);
}

static uint16_t hooks_handshake_request(const hooks_config_t *config, const hooks_fields_t *fields,
                                        const hooks_target_t *split, hooks_request_t *request) {
    request->route = hooks_handshake_route(config, split->path);
    if (request->route == HOOKS_ROUTE_NONE) return HOOKS_STATUS_NOT_FOUND;
    request->product = hooks_product_of(request->route);
    request->query = split->query;
    return hooks_handshake_status(fields);
}

static uint16_t hooks_route_status(const hooks_config_t *config, const hooks_fields_t *fields,
                                   hooks_request_t *request) {
    hooks_target_t split;
    hooks_split_target(fields->target, &split);
    if (hooks_method_is(fields->method, HOOKS_POST_WORD, sizeof HOOKS_POST_WORD - 1)) {
        return hooks_delivery_request(config, fields, &split, request);
    }
    if (hooks_method_is(fields->method, HOOKS_GET_WORD, sizeof HOOKS_GET_WORD - 1)) {
        return hooks_handshake_request(config, fields, &split, request);
    }
    return HOOKS_STATUS_NOT_FOUND;
}

static hooks_head_rc_t hooks_refuse(hooks_request_t *request, uint16_t status) {
    hooks_request_t cleared = {0};
    cleared.status = status;
    *request = cleared;
    return HOOKS_HEAD_REFUSED;
}

static hooks_head_rc_t hooks_head_locate(const uint8_t *bytes, size_t length, hooks_request_t *request) {
    size_t end = 0;
    if (!hooks_head_end(bytes, length, &end)) {
        if (length < HOOKS_HEAD_BYTES_MAX) return HOOKS_HEAD_NEED_MORE;
        return hooks_refuse(request, HOOKS_STATUS_BAD_REQUEST);
    }
    request->head_bytes = end;
    return HOOKS_HEAD_ADMITTED;
}

hooks_head_rc_t hooks_head_check(const hooks_config_t *config, const uint8_t *bytes, size_t length,
                                 hooks_request_t *request) {
    hooks_request_t cleared = {0};
    hooks_head_rc_t located;
    hooks_fields_t fields;
    uint16_t status;
    if (request == NULL) return HOOKS_HEAD_REFUSED;
    *request = cleared;
    if (config == NULL || bytes == NULL || !hooks_config_ok(config)) {
        return hooks_refuse(request, HOOKS_STATUS_INTERNAL);
    }
    located = hooks_head_locate(bytes, length, request);
    if (located != HOOKS_HEAD_ADMITTED) return located;
    status = hooks_scan_fields(bytes, request->head_bytes, &fields);
    if (status != 0) return hooks_refuse(request, status);
    status = hooks_route_status(config, &fields, request);
    if (status != 0) return hooks_refuse(request, status);
    request->status = HOOKS_STATUS_OK;
    return HOOKS_HEAD_ADMITTED;
}
