#include <string.h>

#include "lib/base/core/parse.h"
#include "lib/fmt/httphdr/httphdr.h"

#define LIT(s) ((core_str_t){(s), sizeof(s) - 1})

static bool is_tchar(unsigned char c) {
    return c != '\0' &&
           strchr("0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ!#$%&'*+-.^_`|~", c) != NULL;
}

static bool is_text_byte(unsigned char c) {
    return c == '\t' || (c >= HTTP_CONTROL_LIMIT && c != HTTP_DELETE_CHARACTER);
}

bool http_text_ok(const unsigned char *s, size_t n) {
    size_t i;
    for (i = 0; i < n; i++) {
        if (!is_text_byte(s[i])) {
            return false;
        }
    }
    return true;
}

static bool no_body_status(int status) {
    return status == HTTP_STATUS_NO_CONTENT || status == HTTP_STATUS_NOT_MODIFIED;
}

static http_status_t check_length_line(http_parser_t *p, core_str_t value) {
    uint64_t v;
    if ((p->flags & HTTP_F_CL) != 0u || !core_parse_u64(value, &v)) {
        return HTTP_E_CONTENT_LENGTH;
    }
    if ((p->flags & HTTP_F_TE) != 0u || (no_body_status(p->status) && v != 0)) {
        return HTTP_E_FRAMING;
    }
    p->flags |= HTTP_F_CL;
    p->content_length = v;
    return HTTP_OK;
}

static bool is_chunked_ci(core_str_t v) {
    static const char k[] = "chunked";
    size_t i;
    if (v.len != sizeof k - 1) {
        return false;
    }
    for (i = 0; i < v.len; i++) {
        if (core_ascii_lower(v.ptr[i]) != k[i]) {
            return false;
        }
    }
    return true;
}

static http_status_t check_encoding_line(http_parser_t *p, core_str_t value) {
    if ((p->flags & (HTTP_F_TE | HTTP_F_CL | HTTP_F_MINOR1)) != HTTP_F_MINOR1 || no_body_status(p->status) ||
        !is_chunked_ci(value)) {
        return HTTP_E_FRAMING;
    }
    p->flags |= HTTP_F_TE;
    return HTTP_OK;
}

static http_status_t framing_line(http_parser_t *p, bool trailer, core_str_t name, core_str_t value) {
    bool cl = core_str_eq(name, LIT("content-length"));
    bool te = core_str_eq(name, LIT("transfer-encoding"));
    if (trailer) {
        return (cl || te) ? HTTP_E_FRAMING : HTTP_OK;
    }
    if (cl) {
        return check_length_line(p, value);
    }
    return te ? check_encoding_line(p, value) : HTTP_OK;
}

static bool is_ows(unsigned char c) {
    return c == ' ' || c == '\t';
}

static bool lower_token(unsigned char *l, size_t c) {
    size_t i;
    if (c == 0) {
        return false;
    }
    for (i = 0; i < c; i++) {
        if (!is_tchar(l[i])) {
            return false;
        }
        l[i] = (unsigned char)core_ascii_lower((char)l[i]);
    }
    return true;
}

static core_str_t trim_ows(const unsigned char *l, size_t b, size_t e) {
    while (b < e && is_ows(l[b])) {
        b++;
    }
    while (e > b && is_ows(l[e - 1])) {
        e--;
    }
    return (core_str_t){(const char *)l + b, e - b};
}

typedef struct header_slice_t {
    core_str_t name;
    core_str_t value;
} header_slice_t;

static http_status_t split_header_line(unsigned char *line, size_t length, header_slice_t *slice) {
    const unsigned char *colon;
    size_t name_length;
    if (is_ows(line[0])) {
        return HTTP_E_FOLDING;
    }
    colon = memchr(line, ':', length);
    if (colon == NULL) {
        return HTTP_E_HEADER;
    }
    name_length = (size_t)(colon - line);
    if (!http_text_ok(line + name_length + 1, length - name_length - 1) || !lower_token(line, name_length)) {
        return HTTP_E_HEADER;
    }
    slice->name = (core_str_t){(const char *)line, name_length};
    slice->value = trim_ows(line, name_length + 1, length);
    return HTTP_OK;
}

http_status_t http_header_line(http_parser_t *p, size_t n, bool trailer, http_event_t *ev) {
    header_slice_t slice;
    http_status_t st = split_header_line(p->line, n, &slice);
    if (st != HTTP_OK) {
        return st;
    }
    if (p->header_count >= HTTP_MAX_HEADERS) {
        return HTTP_E_TOO_MANY_HEADERS;
    }
    p->header_count++;
    ev->name = slice.name;
    ev->value = slice.value;
    st = framing_line(p, trailer, slice.name, slice.value);
    if (st != HTTP_OK) {
        return st;
    }
    ev->kind = trailer ? HTTP_EV_TRAILER : HTTP_EV_HEADER;
    return HTTP_OK;
}

http_status_t http_headers_end(http_parser_t *p, http_event_t *ev) {
    ev->kind = HTTP_EV_HEADERS_END;
    if (no_body_status(p->status)) {
        ev->framing = HTTP_FRAMING_NONE;
        p->state = HTTP_ST_END_PENDING;
    } else if ((p->flags & HTTP_F_TE) != 0u) {
        ev->framing = HTTP_FRAMING_CHUNKED;
        p->state = HTTP_ST_CHUNK_SIZE;
    } else if ((p->flags & HTTP_F_CL) != 0u) {
        ev->framing = HTTP_FRAMING_LENGTH;
        ev->content_length = p->content_length;
        p->remaining = p->content_length;
        p->state = p->content_length == 0 ? HTTP_ST_END_PENDING : HTTP_ST_BODY_LENGTH;
    } else {
        ev->framing = HTTP_FRAMING_CLOSE;
        p->state = HTTP_ST_BODY_CLOSE;
    }
    return HTTP_OK;
}
