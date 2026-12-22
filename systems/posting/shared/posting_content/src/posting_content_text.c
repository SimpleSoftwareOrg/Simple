#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/shared/posting_content/src/posting_content_internal.h"

bool pc_all_zero(const void *bytes, size_t count) {
    const uint8_t *data = bytes;
    for (size_t idx = 0; idx < count; idx++) {
        if (data[idx] != 0) return false;
    }
    return true;
}

bool pc_valid_lang(const char lang[EDITORIAL_LANG_BYTES]) {
    unsigned char first = 0;
    unsigned char second = 0;
    memcpy(&first, lang, 1);
    memcpy(&second, lang + 1, 1);
    return first >= 'a' && first <= 'z' && second >= 'a' && second <= 'z';
}

bool pc_valid_variant(const char *name, size_t len) {
    if (name == NULL || len == 0 || len > CALENDAR_IMAGE_VARIANT_MAX) return false;
    for (size_t idx = 0; idx < len; idx++) {
        unsigned char byte = 0;
        memcpy(&byte, name + idx, 1);
        bool lower = byte >= 'a' && byte <= 'z';
        bool digit = byte >= '0' && byte <= '9';
        if (!lower && !digit && byte != '-') return false;
    }
    return true;
}

static bool printable_url_chars(const char *url, size_t len) {
    for (size_t idx = 0; idx < len; idx++) {
        unsigned char byte = 0;
        memcpy(&byte, url + idx, 1);
        if (byte < 0x21u || byte > 0x7Eu) return false;
    }
    return true;
}

bool pc_valid_https_url(const char *url, size_t len, size_t max_len) {
    static const char prefix[] = "https://";
    unsigned char first = 0;
    if (url == NULL || len < 9 || len > max_len || memcmp(url, prefix, 8) != 0) return false;
    memcpy(&first, url + 8, 1);
    if (first == '/' || first == '?' || first == '#') return false;
    return printable_url_chars(url, len);
}

bool pc_url_matches_base(const posting_content_state *state, const char *url, size_t url_len) {
    size_t base_len;
    if (state == NULL || state->has_image_base == 0 || state->image_base_bytes == 0) return false;
    if (state->image_base_bytes > POSTING_CONTENT_IMAGE_BASE_MAX) return false;
    base_len = state->image_base_bytes;
    if (!pc_valid_https_url(url, url_len, CALENDAR_IMAGE_URL_MAX) || url_len < base_len) return false;
    if (memcmp(url, state->image_base, base_len) != 0) return false;
    if (state->image_base[base_len - 1u] == '/' || url_len == base_len) return true;
    return url[base_len] == '/';
}
