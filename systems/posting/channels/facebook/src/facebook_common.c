#include "systems/posting/channels/facebook/facebook_common.h"

#include "lib/base/core/parse.h"
#include "lib/fmt/eutime/eutime.h"
#include "lib/fmt/jutf8/jutf8.h"

enum {
    URL_SCHEME_BYTES = sizeof "https://" - 1,
    HOST_MAX_BYTES = 253,
    LABEL_MAX_BYTES = 63,
    PORT_DIGITS_MAX = sizeof "65535" - 1
};

static bool is_ascii_digit(unsigned char byte_val) {
    return byte_val >= (unsigned char)'0' && byte_val <= (unsigned char)'9';
}

static bool is_host_char(unsigned char byte_val) {
    bool upper = byte_val >= (unsigned char)'A' && byte_val <= (unsigned char)'Z';
    bool lower = byte_val >= (unsigned char)'a' && byte_val <= (unsigned char)'z';
    return upper || lower || is_ascii_digit(byte_val) || byte_val == (unsigned char)'-';
}

bool facebook_is_digits(core_str_t text) {
    if (text.ptr == NULL || text.len == 0) return false;
    for (size_t index = 0; index < text.len; index++) {
        if (!is_ascii_digit((unsigned char)text.ptr[index])) return false;
    }
    return true;
}

static bool find_post_split(core_str_t text, bool *seen_split, size_t *split) {
    *seen_split = false;
    *split = 0;
    for (size_t index = 0; index < text.len; index++) {
        unsigned char byte_val = (unsigned char)text.ptr[index];
        if (byte_val == (unsigned char)'_' && !*seen_split) {
            *seen_split = true;
            *split = index;
        } else if (!is_ascii_digit(byte_val)) {
            return false;
        }
    }
    return true;
}

bool facebook_is_post_id(core_str_t text) {
    bool seen_split = false;
    size_t split = 0;
    if (text.ptr == NULL || text.len == 0 || text.len > FACEBOOK_POST_ID_MAX_BYTES) return false;
    if (!find_post_split(text, &seen_split, &split)) return false;
    return !seen_split || (split > 0 && split + 1 < text.len);
}

bool facebook_is_compound_post_id(core_str_t text) {
    bool seen_split = false;
    size_t split = 0;
    if (text.ptr == NULL || text.len == 0 || text.len > FACEBOOK_POST_ID_MAX_BYTES) return false;
    if (!find_post_split(text, &seen_split, &split)) return false;
    return seen_split && split > 0 && split + 1 < text.len;
}

bool facebook_is_post_of(core_str_t post_id, core_str_t page_id) {
    if (page_id.len == 0 || !facebook_is_compound_post_id(post_id)) return true;
    return post_id.len > page_id.len && post_id.ptr[page_id.len] == '_' && core_str_starts_with(post_id, page_id);
}

static bool check_url_bytes(core_str_t text) {
    for (size_t index = 0; index < text.len; index++) {
        unsigned char byte_val = (unsigned char)text.ptr[index];
        if (!core_ascii_visible(byte_val) || byte_val == (unsigned char)'\\') return false;
    }
    return true;
}

static bool check_host_byte(unsigned char curr, size_t *label_len, unsigned char prev) {
    if (curr == (unsigned char)'.') {
        if (*label_len == 0 || prev == (unsigned char)'-') return false;
        *label_len = 0;
        return true;
    }
    if (!is_host_char(curr)) return false;
    if (*label_len == 0 && curr == (unsigned char)'-') return false;
    *label_len += 1;
    return *label_len <= LABEL_MAX_BYTES;
}

static bool check_host_name(core_str_t host) {
    size_t label_len = 0;
    unsigned char prev = 0;
    if (host.len == 0 || host.len > HOST_MAX_BYTES) return false;
    for (size_t index = 0; index < host.len; index++) {
        unsigned char curr = (unsigned char)host.ptr[index];
        if (!check_host_byte(curr, &label_len, prev)) return false;
        prev = curr;
    }
    return label_len > 0 && prev != (unsigned char)'-';
}

static bool check_port_text(core_str_t port) {
    uint64_t value = 0;
    if (port.len == 0 || port.len > PORT_DIGITS_MAX || port.ptr[0] == '0') return false;
    return core_parse_u64(port, &value) && value >= 1u && value <= UINT16_MAX;
}

static bool check_authority(core_str_t auth) {
    size_t colon = auth.len;
    for (size_t index = 0; index < auth.len; index++) {
        unsigned char curr = (unsigned char)auth.ptr[index];
        if (curr == (unsigned char)'@' || curr == (unsigned char)'[') return false;
        if (curr == (unsigned char)':' && colon == auth.len) colon = index;
    }
    if (!check_host_name((core_str_t){auth.ptr, colon})) return false;
    if (colon == auth.len) return true;
    return check_port_text((core_str_t){auth.ptr + colon + 1, auth.len - colon - 1});
}

static size_t find_url_slash(core_str_t text) {
    size_t slash = URL_SCHEME_BYTES;
    while (slash < text.len && (unsigned char)text.ptr[slash] != (unsigned char)'/') {
        if (text.ptr[slash] == '?' || text.ptr[slash] == '#') return text.len;
        slash += 1;
    }
    return slash;
}

bool facebook_is_https_url(core_str_t text, size_t max_bytes) {
    size_t slash;
    if (text.ptr == NULL || text.len <= URL_SCHEME_BYTES || text.len > max_bytes) return false;
    if (!core_str_starts_with(text, core_str_from_cstr("https://")) || !check_url_bytes(text)) return false;
    slash = find_url_slash(text);
    return slash < text.len && check_authority((core_str_t){text.ptr + URL_SCHEME_BYTES, slash - URL_SCHEME_BYTES});
}

bool facebook_count_utf8_chars(core_str_t text, size_t *char_count) {
    size_t offset = 0;
    size_t total = 0;
    if (char_count == NULL || (text.ptr == NULL && text.len > 0)) return false;
    while (offset < text.len) {
        const unsigned char *cursor = (const unsigned char *)text.ptr + offset;
        size_t step = json_utf8_seq_len(cursor, text.len - offset);
        if (step == 0) return false;
        offset += step;
        total += 1;
    }
    *char_count = total;
    return true;
}

size_t facebook_utf8_cut_len(core_str_t text, size_t max_bytes) {
    size_t offset = 0;
    if (text.ptr == NULL || text.len == 0) return 0;
    while (offset < text.len && offset < max_bytes) {
        const unsigned char *cursor = (const unsigned char *)text.ptr + offset;
        size_t step = json_utf8_seq_len(cursor, text.len - offset);
        if (step == 0 || step > max_bytes - offset) break;
        offset += step;
    }
    return offset;
}

bool facebook_parse_iso_utc(core_str_t text, int64_t *utc_seconds) {
    return eutime_utc_read(text, utc_seconds);
}
