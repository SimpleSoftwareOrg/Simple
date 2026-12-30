#include <string.h>

#include "lib/base/core/parse.h"
#include "lib/fmt/httpreq/httpreq.h"
#include "lib/fmt/httpreq/src/request_priv.h"

#define LIT(s) ((core_str_t){(s), sizeof(s) - 1})

bool httpreq_slice_arg_bad(core_str_t s) {
    return s.ptr == NULL && s.len > 0;
}

static bool fields_arg_bad(const http_field_t *extra, size_t n_extra) {
    size_t i;
    if (extra == NULL && n_extra > 0) {
        return true;
    }
    if (n_extra > HTTP_REQ_MAX_FIELDS) {
        return false;
    }
    for (i = 0; i < n_extra; i++) {
        if (httpreq_slice_arg_bad(extra[i].name) || httpreq_slice_arg_bad(extra[i].value)) {
            return true;
        }
    }
    return false;
}

bool httpreq_args_bad(const http_url_t *url, const http_get_options_t *options) {
    if (url == NULL || options == NULL || httpreq_slice_arg_bad(url->host) || httpreq_slice_arg_bad(url->target)) {
        return true;
    }
    if (httpreq_slice_arg_bad(options->product) || httpreq_slice_arg_bad(options->version)) {
        return true;
    }
    return fields_arg_bad(options->extra, options->n_extra);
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

static bool tchar_basic(unsigned char c) {
    return core_ascii_digit(c) || core_ascii_letter(c) || c == '.' || c == '_' || c == '+' || c == '-';
}

static bool tchar_extra(unsigned char c) {
    static const char punctuation[] = "!#$%&'*^`|~";
    return c != '\0' && memchr(punctuation, c, sizeof punctuation - 1u) != NULL;
}

static bool token_ok(core_str_t s, bool full_token_set) {
    size_t i;
    if (s.len < 1 || s.len > HTTP_REQ_MAX_NAME) {
        return false;
    }
    for (i = 0; i < s.len; i++) {
        unsigned char c = (unsigned char)s.ptr[i];
        bool ok = tchar_basic(c) || (full_token_set && tchar_extra(c));
        if (!ok) {
            return false;
        }
    }
    return true;
}

static char fold(char c) {
    unsigned char byte = (unsigned char)c;
    if (core_ascii_capital(byte)) {
        return (byte | ('a' - 'A')) & INT8_MAX;
    }
    return c;
}

bool httpreq_name_is(core_str_t n, core_str_t lower) {
    size_t i;
    if (n.len != lower.len) {
        return false;
    }
    for (i = 0; i < n.len; i++) {
        if (fold(n.ptr[i]) != lower.ptr[i]) {
            return false;
        }
    }
    return true;
}

static bool name_reserved(core_str_t n) {
    return httpreq_name_is(n, LIT("host")) || httpreq_name_is(n, LIT("user-agent")) ||
           httpreq_name_is(n, LIT("accept")) || httpreq_name_is(n, LIT("connection")) ||
           httpreq_name_is(n, LIT("content-length")) || httpreq_name_is(n, LIT("transfer-encoding"));
}

static bool is_ws(char c) {
    return c == ' ' || c == '\t';
}

static bool value_ok(core_str_t v) {
    size_t i;
    if (v.len > HTTP_REQ_MAX_VALUE) {
        return false;
    }
    if (v.len > 0 && (is_ws(v.ptr[0]) || is_ws(v.ptr[v.len - 1]))) {
        return false;
    }
    for (i = 0; i < v.len; i++) {
        unsigned char c = (unsigned char)v.ptr[i];
        if ((c < HTTP_VISIBLE_FIRST || c > HTTP_VISIBLE_LAST) && !is_ws((char)c)) {
            return false;
        }
    }
    return true;
}

static bool fields_invalid(const http_field_t *extra, size_t n_extra) {
    size_t i;
    if (n_extra > HTTP_REQ_MAX_FIELDS) {
        return true;
    }
    for (i = 0; i < n_extra; i++) {
        if (!token_ok(extra[i].name, true) || name_reserved(extra[i].name) || !value_ok(extra[i].value)) {
            return true;
        }
    }
    return false;
}

bool httpreq_invalid(const http_url_t *url, const http_get_options_t *options) {
    if (!http_host_valid(url->host) || url->port == 0 || !target_ok(url->target)) {
        return true;
    }
    if (!token_ok(options->product, false) || !token_ok(options->version, false)) {
        return true;
    }
    return fields_invalid(options->extra, options->n_extra);
}

static void put_extra_fields(core_buf_t *out, const http_field_t *extra, size_t n_extra) {
    size_t i;
    for (i = 0; i < n_extra; i++) {
        core_buf_put_str(out, extra[i].name);
        core_buf_put_str(out, LIT(": "));
        core_buf_put_str(out, extra[i].value);
        core_buf_put_str(out, LIT("\r\n"));
    }
}

static void put_get_with_request(core_buf_t *out, const http_url_t *url, const http_get_options_t *options) {
    core_buf_put_str(out, LIT("GET "));
    core_buf_put_str(out, url->target);
    core_buf_put_str(out, LIT(" HTTP/1.1\r\nHost: "));
    core_buf_put_str(out, url->host);
    if (url->port != HTTPS_DEFAULT_PORT) {
        core_buf_put_char(out, ':');
        core_buf_put_u64(out, url->port);
    }
    core_buf_put_str(out, LIT("\r\nUser-Agent: "));
    core_buf_put_str(out, options->product);
    core_buf_put_char(out, '/');
    core_buf_put_str(out, options->version);
    core_buf_put_str(out, LIT("\r\n"));
    put_extra_fields(out, options->extra, options->n_extra);
    core_buf_put_str(out, LIT("Accept: */*\r\nConnection: close\r\n\r\n"));
}

http_status_t http_request_write_with(core_buf_t *out, const http_url_t *url, const http_get_options_t *options) {
    if (out == NULL || httpreq_args_bad(url, options)) {
        return HTTP_E_ARG;
    }
    if (httpreq_invalid(url, options)) {
        return HTTP_E_INVALID;
    }
    put_get_with_request(out, url, options);
    return core_buf_overflow(out) ? HTTP_E_OVERFLOW : HTTP_OK;
}
