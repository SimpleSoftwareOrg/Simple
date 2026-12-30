#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/parse.h"
#include "systems/posting/channels/catalog/channels_catalog.h"

static const char address_scheme[] = "https://";

enum { ADDRESS_SCHEME_BYTES = sizeof address_scheme - 1, ADDRESS_HOST_MIN = 2, ADDRESS_MIN = ADDRESS_SCHEME_BYTES + ADDRESS_HOST_MIN };

static bool address_byte_ok(unsigned char byte) {
    return core_ascii_visible(byte) && byte != (unsigned char)'\\';
}

static bool address_chars_ok(const unsigned char *src, size_t len) {
    for (size_t index = 0; index < len; index++) {
        if (!address_byte_ok(src[index])) return false;
    }
    return true;
}

static bool authority_ok(const unsigned char *src, size_t len) {
    size_t end = ADDRESS_SCHEME_BYTES;
    while (end < len && src[end] != (unsigned char)'/' && src[end] != (unsigned char)'?' &&
           src[end] != (unsigned char)'#') {
        if (src[end] == (unsigned char)'@') return false;
        end += 1u;
    }
    if (end == ADDRESS_SCHEME_BYTES) return false;
    return src[ADDRESS_SCHEME_BYTES] != (unsigned char)':';
}

static bool address_letter_same(unsigned char left, unsigned char right) {
    if (left == right) return true;
    if (left < (unsigned char)'A' || left > (unsigned char)'Z') return false;
    return right == (unsigned char)'a' + (left - (unsigned char)'A');
}

static bool query_name_has_word(const unsigned char *name, size_t len, const char *word, size_t word_len) {
    if (word_len == 0u || word_len > len) return false;
    for (size_t pos = 0; pos + word_len <= len; pos++) {
        bool match = true;
        for (size_t idx = 0; idx < word_len; idx++) {
            if (!address_letter_same(name[pos + idx], (unsigned char)word[idx])) {
                match = false;
                break;
            }
        }
        if (match) return true;
    }
    return false;
}

static bool query_name_sensitive(const unsigned char *name, size_t len) {
    static const char *const words[] = {
        "token", "secret", "key", "auth", "sig", "signature",
        "pass", "password", "credential", "session", "access"
    };
    for (size_t index = 0; index < sizeof words / sizeof words[0]; index++) {
        size_t word_len = strlen(words[index]);
        if (query_name_has_word(name, len, words[index], word_len)) return true;
    }
    return false;
}

static bool query_ok(const unsigned char *src, size_t start, size_t end) {
    size_t pos = start;
    while (pos < end) {
        size_t sep = pos;
        size_t name_end = pos;
        while (sep < end && src[sep] != (unsigned char)'&' && src[sep] != (unsigned char)';') sep += 1u;
        while (name_end < sep && src[name_end] != (unsigned char)'=') name_end += 1u;
        if (name_end > pos && query_name_sensitive(src + pos, name_end - pos)) return false;
        pos = sep + 1u;
    }
    return true;
}

static bool query_part_ok(const unsigned char *src, size_t len) {
    size_t pos = ADDRESS_SCHEME_BYTES;
    size_t end;
    while (pos < len && src[pos] != (unsigned char)'?' && src[pos] != (unsigned char)'#') pos += 1u;
    if (pos >= len || src[pos] != (unsigned char)'?') return true;
    end = pos + 1u;
    while (end < len && src[end] != (unsigned char)'#') end += 1u;
    return query_ok(src, pos + 1u, end);
}

bool channels_address_valid(const void *src, size_t len) {
    const unsigned char *bytes = src;
    if (bytes == NULL || len < ADDRESS_MIN || len > CHANNELS_ADDRESS_MAX) return false;
    if (memcmp(bytes, address_scheme, ADDRESS_SCHEME_BYTES) != 0) return false;
    if (!address_chars_ok(bytes, len)) return false;
    if (!authority_ok(bytes, len)) return false;
    return query_part_ok(bytes, len);
}
