#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "apps/club/venue/club_venue.h"
#include "systems/outside/d1/d1_parse/d1_parse.h"

enum { SCHEME_BYTES = 8 };

static bool without_query_or_fragment(core_str_t value) {
    for (size_t index = 0; index < value.len; index++) {
        if (value.ptr[index] == '?' || value.ptr[index] == '#') return false;
    }
    return true;
}

static bool image_base_ok(core_str_t value) {
    if (!d1_content_base_ok(value.ptr, value.len)) return false;
    if (value.ptr[SCHEME_BYTES] == '/' || value.ptr[SCHEME_BYTES] == ':') return false;
    return without_query_or_fragment(value);
}

static bool image_base_narrowed(size_t length, uint16_t *narrow) {
    if (length > UINT16_MAX) return false;
    memcpy(narrow, &length, sizeof *narrow);
    return true;
}

club_venue_refusal club_venue_image_base(core_str_t value, club_venue_image *image) {
    const club_venue_refusal accepted = {.rule = VENUE_OK, .key = VENUE_KEY_IMAGE_BASE};
    const club_venue_refusal refusal = {.rule = VENUE_NOT_AN_IMAGE_BASE, .key = VENUE_KEY_IMAGE_BASE};
    memset(image, 0, sizeof *image);
    if (!club_venue_present(value)) return accepted;
    if (!image_base_ok(value) || !image_base_narrowed(value.len, &image->fixed.url_len)) return refusal;
    memcpy(image->url, value.ptr, value.len);
    return accepted;
}
