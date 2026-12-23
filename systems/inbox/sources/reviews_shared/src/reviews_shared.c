#include <string.h>

#include "lib/base/core/buf.h"
#include "systems/inbox/sources/reviews_shared/reviews_shared.h"

static bool segment_char_ok(unsigned char symbol) {
    if ((symbol >= 'A' && symbol <= 'Z') || (symbol >= 'a' && symbol <= 'z')) return true;
    if (symbol >= '0' && symbol <= '9') return true;
    return symbol == '-' || symbol == '.' || symbol == '_' || symbol == '~';
}

bool reviews_shared_number_ok(core_str_t number) {
    if (number.ptr == NULL || number.len < 1U || number.len > REVIEWS_SHARED_NUMBER_MAX) return false;
    for (size_t index = 0U; index < number.len; index++) {
        uint8_t byte = (uint8_t)number.ptr[index];
        if (byte < (uint8_t)'0' || byte > (uint8_t)'9') return false;
    }
    return true;
}

static bool segment_length_ok(size_t len) {
    return len >= 1U && len <= REVIEWS_SHARED_SEGMENT_MAX;
}

static bool segment_dots_bad(const char *bytes, size_t len) {
    if (len == 1U && bytes[0] == '.') return true;
    return len == 2U && bytes[0] == '.' && bytes[1] == '.';
}

bool reviews_shared_segment_ok(const char *bytes, size_t len) {
    if (bytes == NULL || !segment_length_ok(len)) return false;
    if (segment_dots_bad(bytes, len)) return false;
    for (size_t index = 0U; index < len; index++) {
        if (!segment_char_ok((unsigned char)bytes[index])) return false;
    }
    return true;
}

bool reviews_shared_star_rating(core_str_t text, uint8_t *out_stars) {
    if (core_str_eq(text, core_str_from_cstr("STAR_RATING_UNSPECIFIED"))) *out_stars = 0;
    else if (core_str_eq(text, core_str_from_cstr("ONE"))) *out_stars = 1;
    else if (core_str_eq(text, core_str_from_cstr("TWO"))) *out_stars = 2;
    else if (core_str_eq(text, core_str_from_cstr("THREE"))) *out_stars = 3;
    else if (core_str_eq(text, core_str_from_cstr("FOUR"))) *out_stars = 4;
    else if (core_str_eq(text, core_str_from_cstr("FIVE"))) *out_stars = 5;
    else return false;
    return true;
}

static bool build_prefix(reviews_shared_target target, char *room, core_str_t *out_prefix) {
    core_buf_t buf;
    if (!core_buf_init(&buf, room, REVIEWS_SHARED_PREFIX_MAX)) return false;
    core_buf_put_str(&buf, core_str_from_cstr("accounts/"));
    core_buf_put_str(&buf, target.account);
    core_buf_put_str(&buf, core_str_from_cstr("/locations/"));
    core_buf_put_str(&buf, target.location);
    core_buf_put_str(&buf, core_str_from_cstr("/reviews/"));
    if (core_buf_overflow(&buf)) return false;
    *out_prefix = core_buf_str(&buf);
    return true;
}

bool reviews_shared_name_id(reviews_shared_target target, core_str_t name,
                            char out_id[REVIEWS_SHARED_SEGMENT_MAX], uint16_t *out_len) {
    char room[REVIEWS_SHARED_PREFIX_MAX];
    core_str_t prefix;
    core_str_t tail;
    if (out_id == NULL || out_len == NULL || name.ptr == NULL) return false;
    if (!build_prefix(target, room, &prefix)) return false;
    if (!core_str_starts_with(name, prefix)) return false;
    tail = (core_str_t){name.ptr + prefix.len, name.len - prefix.len};
    if (!reviews_shared_segment_ok(tail.ptr, tail.len)) return false;
    memcpy(out_id, tail.ptr, tail.len);
    memcpy(out_len, &tail.len, sizeof *out_len);
    return true;
}
