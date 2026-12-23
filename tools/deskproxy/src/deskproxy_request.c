#include "tools/deskproxy/deskproxy.h"

static const core_str_t line_end = {"\r\n", 2u};
static const core_str_t one_space = {" ", 1u};
static const core_str_t colon = {":", 1u};
static const core_str_t slash = {"/", 1u};
static const core_str_t plain_scheme = {"http://", 7u};
static const core_str_t connect_word = {"CONNECT", 7u};
static const core_str_t version_word = {"HTTP/1.1", 8u};

static bool deskproxy_port_read(core_str_t text, uint16_t *out) {
    uint32_t value = 0;
    if (text.len == 0u || text.len > 5u || text.ptr[0] == '0') {
        return false;
    }
    for (size_t index = 0; index < text.len; index++) {
        char digit = text.ptr[index];
        if (digit < '0' || digit > '9') {
            return false;
        }
        value = value * 10u + (uint32_t)(digit - '0');
    }
    if (value > UINT16_MAX) {
        return false;
    }
    *out = (uint16_t)value;
    return true;
}

static bool deskproxy_method_valid(core_str_t method) {
    for (size_t index = 0; index < method.len; index++) {
        if (method.ptr[index] < 'A' || method.ptr[index] > 'Z') {
            return false;
        }
    }
    return method.len > 0u && method.len <= 16u;
}

static bool deskproxy_target_visible(core_str_t target) {
    for (size_t index = 0; index < target.len; index++) {
        if (target.ptr[index] < '!' || target.ptr[index] > '~') {
            return false;
        }
    }
    return target.len > 0u;
}

static bool deskproxy_connect_read(core_str_t target, deskproxy_request *out) {
    core_str_t port;
    out->plain = false;
    return core_str_split_once(target, colon, &out->host, &port) && deskproxy_port_read(port, &out->port);
}

static bool deskproxy_plain_read(core_str_t target, deskproxy_request *out) {
    core_str_t place;
    core_str_t path;
    core_str_t port;
    if (!core_str_starts_with(target, plain_scheme)) {
        return false;
    }
    core_str_t rest = {target.ptr + plain_scheme.len, target.len - plain_scheme.len};
    if (!core_str_split_once(rest, slash, &place, &path)) {
        return false;
    }
    out->plain = true;
    out->port = DESKPROXY_PLAIN_PORT;
    if (!core_str_split_once(place, colon, &out->host, &port)) {
        out->host = place;
        return true;
    }
    return deskproxy_port_read(port, &out->port);
}

bool deskproxy_request_read(core_str_t head, deskproxy_request *out) {
    core_str_t line;
    core_str_t rest;
    core_str_t method;
    core_str_t target;
    core_str_t version;
    *out = (deskproxy_request){{NULL, 0u}, 0u, false};
    if (!core_str_split_once(head, line_end, &line, &rest) || !core_str_split_once(line, one_space, &method, &rest) ||
        !core_str_split_once(rest, one_space, &target, &version)) {
        return false;
    }
    if (!core_str_eq(version, version_word) || !deskproxy_method_valid(method) || !deskproxy_target_visible(target)) {
        return false;
    }
    return core_str_eq(method, connect_word) ? deskproxy_connect_read(target, out) : deskproxy_plain_read(target, out);
}
