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

bool pc_url_matches_base(const posting_content_state *state, const char *url, size_t url_len) {
    if (state == NULL) return false;
    return posting_pictures_under_base(posting_content_image_base(state), (core_str_t){.ptr = url, .len = url_len});
}
