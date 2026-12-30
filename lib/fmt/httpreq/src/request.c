#include "lib/fmt/httpreq/httpreq.h"

#include "lib/base/core/parse.h"

#define LIT(s) ((core_str_t){(s), sizeof(s) - 1})

static bool slice_arg_bad(core_str_t s) {
    return s.ptr == NULL && s.len > 0;
}

static bool target_ok(core_str_t t) {
    size_t i;
    core_str_t rest;
    if (t.len == 0 || t.ptr[0] != '/') {
        return false;
    }
    rest = (core_str_t){t.ptr + 1, t.len - 1};
    for (i = 0; i < rest.len; i++) {
        unsigned char c = (unsigned char)rest.ptr[i];
        if (c < HTTP_VISIBLE_FIRST || c > HTTP_VISIBLE_LAST) {
            return false;
        }
    }
    return true;
}

static bool version_punct_ok(unsigned char c) {
    return c == '.' || c == '_' || c == '+' || c == '-';
}

static bool version_char_ok(unsigned char c) {
    return core_ascii_digit(c) || core_ascii_letter(c) || version_punct_ok(c);
}

static bool version_ok(core_str_t v) {
    size_t i;
    if (v.len < 1 || v.len > HTTP_REQ_MAX_NAME) {
        return false;
    }
    for (i = 0; i < v.len; i++) {
        if (!version_char_ok((unsigned char)v.ptr[i])) {
            return false;
        }
    }
    return true;
}

static bool request_args_bad(const http_url_t *url, core_str_t product, core_str_t version) {
    if (url == NULL || slice_arg_bad(url->host) || slice_arg_bad(url->target)) {
        return true;
    }
    return slice_arg_bad(product) || slice_arg_bad(version);
}

static bool request_values_valid(const http_url_t *url, core_str_t product, core_str_t version) {
    if (!http_host_valid(url->host) || url->port == 0 || !target_ok(url->target)) {
        return false;
    }
    return version_ok(product) && version_ok(version);
}

static void put_get_request(core_buf_t *out, const http_url_t *url, core_str_t product, core_str_t version) {
    core_buf_put_str(out, LIT("GET "));
    core_buf_put_str(out, url->target);
    core_buf_put_str(out, LIT(" HTTP/1.1\r\nHost: "));
    core_buf_put_str(out, url->host);
    if (url->port != HTTPS_DEFAULT_PORT) {
        core_buf_put_char(out, ':');
        core_buf_put_u64(out, url->port);
    }
    core_buf_put_str(out, LIT("\r\nUser-Agent: "));
    core_buf_put_str(out, product);
    core_buf_put_char(out, '/');
    core_buf_put_str(out, version);
    core_buf_put_str(out, LIT("\r\nAccept: */*\r\nConnection: close\r\n\r\n"));
}

http_status_t http_request_write(core_buf_t *out, const http_url_t *url, core_str_t product, core_str_t version) {
    if (out == NULL || request_args_bad(url, product, version)) {
        return HTTP_E_ARG;
    }
    if (!request_values_valid(url, product, version)) {
        return HTTP_E_INVALID;
    }
    if (core_buf_overflow(out)) {
        return HTTP_E_OVERFLOW;
    }
    put_get_request(out, url, product, version);
    return core_buf_overflow(out) ? HTTP_E_OVERFLOW : HTTP_OK;
}
