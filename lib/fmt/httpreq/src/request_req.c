#include "lib/fmt/httpreq/httpreq.h"
#include "lib/fmt/httpreq/src/request_priv.h"

#define LIT(s) ((core_str_t){(s), sizeof(s) - 1})

static bool has_content_type(const http_field_t *extra, size_t n_extra) {
    size_t i;
    for (i = 0; i < n_extra; i++) {
        if (httpreq_name_is(extra[i].name, LIT("content-type"))) {
            return true;
        }
    }
    return false;
}

static bool is_ows(char c) {
    return c == ' ' || c == '\t';
}

static bool is_ctype_byte(unsigned char c) {
    return (c >= HTTP_VISIBLE_FIRST && c <= HTTP_VISIBLE_LAST) || is_ows((char)c);
}

static bool ctype_ok(core_str_t v) {
    size_t i;
    if (v.len < 1 || v.len > HTTP_REQ_MAX_CTYPE) {
        return false;
    }
    if (is_ows(v.ptr[0]) || is_ows(v.ptr[v.len - 1])) {
        return false;
    }
    for (i = 0; i < v.len; i++) {
        if (!is_ctype_byte((unsigned char)v.ptr[i])) {
            return false;
        }
    }
    return true;
}

static bool req_invalid(const http_url_t *url, const http_req_t *req) {
    const http_get_options_t options = {req->product, req->version, req->extra, req->n_extra};
    if (httpreq_invalid(url, &options) || has_content_type(req->extra, req->n_extra)) {
        return true;
    }
    if (req->method == HTTP_METHOD_GET) {
        return req->content_type.len > 0 || req->body.len > 0;
    }
    if (req->method != HTTP_METHOD_POST && req->method != HTTP_METHOD_PUT) {
        return true;
    }
    return !ctype_ok(req->content_type) || req->body.len > HTTP_REQ_MAX_BODY;
}

static core_str_t method_name(http_method_t m) {
    if (m == HTTP_METHOD_GET) {
        return LIT("GET");
    }
    return m == HTTP_METHOD_POST ? LIT("POST") : LIT("PUT");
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

static void put_head(core_buf_t *out, const http_url_t *url, const http_req_t *req) {
    core_buf_put_str(out, method_name(req->method));
    core_buf_put_char(out, ' ');
    core_buf_put_str(out, url->target);
    core_buf_put_str(out, LIT(" HTTP/1.1\r\nHost: "));
    core_buf_put_str(out, url->host);
    if (url->port != HTTPS_DEFAULT_PORT) {
        core_buf_put_char(out, ':');
        core_buf_put_u64(out, url->port);
    }
    core_buf_put_str(out, LIT("\r\nUser-Agent: "));
    core_buf_put_str(out, req->product);
    core_buf_put_char(out, '/');
    core_buf_put_str(out, req->version);
    core_buf_put_str(out, LIT("\r\n"));
    put_extra_fields(out, req->extra, req->n_extra);
}

static void put_request_message(core_buf_t *out, const http_url_t *url, const http_req_t *req) {
    put_head(out, url, req);
    if (req->method != HTTP_METHOD_GET) {
        core_buf_put_str(out, LIT("Content-Type: "));
        core_buf_put_str(out, req->content_type);
        core_buf_put_str(out, LIT("\r\nContent-Length: "));
        core_buf_put_u64(out, req->body.len);
        core_buf_put_str(out, LIT("\r\n"));
    }
    core_buf_put_str(out, LIT("Accept: */*\r\nConnection: close\r\n\r\n"));
    if (req->method != HTTP_METHOD_GET) {
        core_buf_put_str(out, req->body);
    }
}

http_status_t http_request_write_req(core_buf_t *out, const http_url_t *url, const http_req_t *req) {
    http_get_options_t options;
    if (out == NULL || req == NULL || httpreq_slice_arg_bad(req->content_type) || httpreq_slice_arg_bad(req->body)) {
        return HTTP_E_ARG;
    }
    options = (http_get_options_t){req->product, req->version, req->extra, req->n_extra};
    if (httpreq_args_bad(url, &options)) {
        return HTTP_E_ARG;
    }
    if (req_invalid(url, req)) {
        return HTTP_E_INVALID;
    }
    put_request_message(out, url, req);
    return core_buf_overflow(out) ? HTTP_E_OVERFLOW : HTTP_OK;
}
