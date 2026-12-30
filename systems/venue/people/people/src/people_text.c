#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/parse.h"
#include "lib/fmt/jutf8/jutf8.h"
#include "systems/venue/people/people/src/people_glue.h"

enum { EMAIL_MIN_BYTES = 3 };

static bool people_utf8_without_control(const uint8_t *bytes, size_t count) {
    size_t place = 0;
    while (place < count) {
        size_t length;
        if (core_ascii_control(bytes[place])) return false;
        length = json_utf8_seq_len(bytes + place, count - place);
        if (length == 0) return false;
        place += length;
    }
    return true;
}

bool people_name_ok(core_str_t name) {
    const uint8_t *bytes = (const uint8_t *)name.ptr;
    if (bytes == NULL || name.len == 0 || name.len > PEOPLE_NAME_MAX) return false;
    if (bytes[0] == ' ' || bytes[name.len - 1u] == ' ') return false;
    return people_utf8_without_control(bytes, name.len);
}

bool people_email_ok(core_str_t email) {
    size_t signs = 0;
    if (email.ptr == NULL || email.len < EMAIL_MIN_BYTES || email.len > PEOPLE_EMAIL_MAX) return false;
    for (size_t place = 0; place < email.len; place++) {
        if (!core_ascii_visible((uint8_t)email.ptr[place])) return false;
        if (email.ptr[place] == '@') signs++;
    }
    return signs == 1u && email.ptr[0] != '@' && email.ptr[email.len - 1u] != '@';
}

core_str_t people_local_part(core_str_t email) {
    const char *sign = email.len == 0 ? NULL : memchr(email.ptr, '@', email.len);
    return (core_str_t){email.ptr, sign == NULL ? email.len : (size_t)(sign - email.ptr)};
}

bool people_same_text(core_str_t left, core_str_t right) {
    if (left.len != right.len) return false;
    return left.len == 0 || memcmp(left.ptr, right.ptr, left.len) == 0;
}
