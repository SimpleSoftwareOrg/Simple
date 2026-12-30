/* lib/fmt/url/src/base.c: base-URL validation and normalisation (see url.h). */
#include "lib/fmt/url/url.h"

#include "lib/base/core/parse.h"

#define LIT(s) ((core_str_t){(s), sizeof(s) - 1U})

enum { HTTPS_PREFIX_LENGTH = sizeof "https://" - 1, HTTP_PREFIX_LENGTH = sizeof "http://" - 1 };

static bool bad_ptr(core_str_t s) {
    return s.ptr == NULL && s.len > 0;
}

static url_status_t finish(const core_buf_t *out) {
    return core_buf_overflow(out) ? URL_E_OVERFLOW : URL_OK;
}

bool url_base_is_valid(core_str_t s) {
    if (s.len == 0 || s.ptr == NULL) {
        return false;
    }
    for (size_t i = 0; i < s.len; i++) {
        unsigned char c = (unsigned char)s.ptr[i];
        if (!(core_ascii_small(c) || core_ascii_digit(c) || c == '.' || c == '-')) {
            return false;
        }
    }
    return true;
}

static core_str_t strip_scheme(core_str_t raw) {
    if (core_str_starts_with(raw, LIT("https://"))) {
        return (core_str_t){raw.ptr + HTTPS_PREFIX_LENGTH, raw.len - HTTPS_PREFIX_LENGTH};
    }
    if (core_str_starts_with(raw, LIT("http://"))) {
        return (core_str_t){raw.ptr + HTTP_PREFIX_LENGTH, raw.len - HTTP_PREFIX_LENGTH};
    }
    return raw;
}

static core_str_t strip_trailing_slash(core_str_t raw) {
    if (raw.ptr[raw.len - 1U] == '/') {
        raw.len--;
    }
    return raw;
}

url_status_t url_base_normalize(core_str_t raw, core_buf_t *out) {
    if (out == NULL || bad_ptr(raw)) {
        return URL_E_ARG;
    }
    if (raw.len == 0) {
        return URL_E_INVALID;
    }
    raw = strip_scheme(raw);
    if (raw.len == 0) {
        return URL_E_INVALID;
    }
    raw = strip_trailing_slash(raw);
    if (!url_base_is_valid(raw)) {
        return URL_E_INVALID;
    }
    core_buf_put_str(out, raw);
    return finish(out);
}

