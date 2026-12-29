#include "systems/posting/channels/gbp_common/gbp_common.h"

#include "lib/fmt/jutf8/jutf8.h"

bool gbp_utf8_count(core_str_t text, size_t *out_count) {
    size_t pos = 0; size_t count = 0;
    if (out_count == NULL || (text.ptr == NULL && text.len > 0)) return false;
    while (pos < text.len) {
        size_t step = json_utf8_seq_len((const unsigned char *)text.ptr + pos, text.len - pos); if (step == 0) return false;
        pos += step; count += 1;
    }
    *out_count = count;
    return true;
}

enum { GBP_SPACE = 0x20, GBP_DELETE = 0x7F };

static bool valid_url_char(unsigned char ch_val) {
    return ch_val > GBP_SPACE && ch_val < GBP_DELETE;
}

bool gbp_valid_https_url(core_str_t url) {
    core_str_t scheme = core_str_from_cstr("https://");
    if (url.ptr == NULL || url.len <= scheme.len || url.len > GBP_URL_MAX_BYTES) return false; if (!core_str_starts_with(url, scheme)) return false;
    if (url.ptr[scheme.len] == '/') return false;
    for (size_t idx = scheme.len; idx < url.len; idx++) {
        if (!valid_url_char((unsigned char)url.ptr[idx])) return false;
    }
    return true;
}

static bool valid_segment_char(unsigned char ch_val) {
    bool is_alpha = (ch_val >= 'a' && ch_val <= 'z') || (ch_val >= 'A' && ch_val <= 'Z'); bool is_digit = ch_val >= '0' && ch_val <= '9';
    return is_alpha || is_digit || ch_val == '-' || ch_val == '_' || ch_val == '.';
}

static bool consume_literal(core_str_t name, size_t *pos, const char *lit) {
    core_str_t prefix = core_str_from_cstr(lit); core_str_t rest;
    if (*pos > name.len) return false; rest = (core_str_t){name.ptr + *pos, name.len - *pos};
    if (!core_str_starts_with(rest, prefix)) return false;
    *pos += prefix.len;
    return true;
}

static bool consume_segment(core_str_t name, size_t *pos) {
    bool names_something = false;
    while (*pos < name.len && valid_segment_char((unsigned char)name.ptr[*pos])) {
        if (name.ptr[*pos] != '.') names_something = true;
        *pos += 1;
    }
    return names_something;
}

bool gbp_valid_post_name(core_str_t name) {
    size_t pos = 0; if (name.ptr == NULL || name.len == 0 || name.len > GBP_REMOTE_NAME_MAX) return false;
    if (!consume_literal(name, &pos, "accounts/")) return false; if (!consume_segment(name, &pos)) return false;
    if (!consume_literal(name, &pos, "/locations/")) return false; if (!consume_segment(name, &pos)) return false;
    if (!consume_literal(name, &pos, "/localPosts/")) return false; if (!consume_segment(name, &pos)) return false;
    return pos == name.len;
}

core_str_t gbp_short_post_id(core_str_t name) {
    core_str_t marker = core_str_from_cstr("/localPosts/"); size_t pos;
    if (!gbp_valid_post_name(name)) return (core_str_t){NULL, 0}; pos = core_str_find(name, marker);
    if (pos == CORE_NPOS) return (core_str_t){NULL, 0}; pos += marker.len;
    return (core_str_t){name.ptr + pos, name.len - pos};
}

core_str_t gbp_post_location(core_str_t name) {
    core_str_t before = core_str_from_cstr("/locations/");
    core_str_t after = core_str_from_cstr("/localPosts/");
    size_t start;
    size_t end;
    if (!gbp_valid_post_name(name)) return (core_str_t){NULL, 0};
    start = core_str_find(name, before) + before.len;
    end = core_str_find(name, after);
    return (core_str_t){name.ptr + start, end - start};
}

bool gbp_valid_place_id(core_str_t place) {
    if (place.ptr == NULL || place.len == 0) return false;
    for (size_t idx = 0; idx < place.len; idx++) {
        unsigned char ch_val = (unsigned char)place.ptr[idx];
        if (ch_val == '.' || !valid_segment_char(ch_val)) return false;
    }
    return true;
}
