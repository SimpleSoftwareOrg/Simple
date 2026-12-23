#include <stdlib.h>
#include <string.h>

#include "systems/posting/editorial/message_number/message_number.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void number_fuzz_require(bool holds) {
    if (!holds) abort();
}

static core_str_t number_fuzz_part(const char **text, size_t *left) {
    const char *end = *left == 0 ? NULL : memchr(*text, '\n', *left);
    size_t length = end == NULL ? *left : (size_t)(end - *text);
    core_str_t part = {*text, length};
    size_t used = end == NULL ? length : length + 1u;
    *text += used;
    *left -= used;
    return part;
}

static bool number_fuzz_is_bare(message_number_service service) {
    return service == MESSAGE_NUMBER_BUSINESS || service == MESSAGE_NUMBER_PHOTO;
}

static void number_fuzz_kept(const message_number_place *place, core_str_t kept) {
    core_str_t shown = message_number_shown(kept);
    if (kept.len == 0) return;
    number_fuzz_require(kept.len <= MESSAGE_NUMBER_MAX && place->is_unknown == 0 && place->service != MESSAGE_NUMBER_NONE);
    number_fuzz_require(shown.len > 0 && message_number_same(kept, kept, true));
    if (number_fuzz_is_bare(place->service)) {
        number_fuzz_require(shown.len == kept.len);
        return;
    }
    if (place->service == MESSAGE_NUMBER_BOT) number_fuzz_require(shown.len <= 18u && shown.ptr[0] != '0');
    number_fuzz_require(core_str_starts_with(kept, place->home) && (place->home.len == 0 || kept.len > place->home.len + 1u));
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    const char *text = (const char *)data;
    size_t left = size;
    message_number_place place = {.service = MESSAGE_NUMBER_NONE};
    message_number_given given;
    message_number kept;
    if (size < 2u) return 0;
    if (data[0] % 5u == 1u) place.service = MESSAGE_NUMBER_BOT;
    if (data[0] % 5u == 2u) place.service = MESSAGE_NUMBER_FEED;
    if (data[0] % 5u == 3u) place.service = MESSAGE_NUMBER_BUSINESS;
    if (data[0] % 5u == 4u) place.service = MESSAGE_NUMBER_PHOTO;
    place.is_unknown = data[1] % 8u == 7u ? 1u : 0u;
    text += 2;
    left -= 2u;
    place.home = number_fuzz_part(&text, &left);
    place.location = number_fuzz_part(&text, &left);
    given.message = number_fuzz_part(&text, &left);
    given.url = number_fuzz_part(&text, &left);
    (void)message_number_read(&place, &given, &kept);
    number_fuzz_kept(&place, message_number_text(&kept));
    (void)message_number_same(given.message, given.url, data[1] % 2u == 1u);
    return 0;
}
