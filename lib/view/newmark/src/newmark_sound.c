#include <string.h>

#include "lib/fmt/jutf8/jutf8.h"
#include "lib/view/newmark/src/newmark_internal.h"

enum { SOUND_DELETE = 0x7F };

static bool sound_sign(core_str_t text, size_t place, size_t bytes) {
    const unsigned char *signs = (const unsigned char *)text.ptr;
    if (bytes == 0 || signs[place] < ' ' || signs[place] == SOUND_DELETE) return false;
    return !json_utf8_hidden(signs + place, bytes) || json_utf8_in_emoji(signs, text.len, place);
}

static bool sound_words(core_str_t text, size_t most) {
    size_t place = 0;
    if (text.len == 0 || text.len > most || core_str_trim(text).len != text.len) return false;
    while (place < text.len) {
        size_t bytes = json_utf8_seq_len((const unsigned char *)text.ptr + place, text.len - place);
        if (!sound_sign(text, place, bytes)) return false;
        place += bytes;
    }
    return true;
}

static bool sound_places(const newmark_change *change) {
    if (change->place_count > NEWMARK_PLACES_MAX) return false;
    for (uint32_t index = 0; index < change->place_count; index++) {
        if (!sound_words(change->places[index], NEWMARK_PLACE_MAX)) return false;
    }
    return true;
}

static bool sound_address(core_str_t address) {
    static const char signs[] = "abcdefghijklmnopqrstuvwxyz0123456789.-:/_~";
    core_str_t start = core_str_from_cstr("https://");
    core_str_t host;
    if (address.len == 0) return true;
    if (address.len > NEWMARK_ADDRESS_MAX || !core_str_starts_with(address, start)) return false;
    for (size_t place = 0; place < address.len; place++) {
        if (memchr(signs, address.ptr[place], sizeof signs - 1) == NULL) return false;
    }
    host = (core_str_t){.ptr = address.ptr + start.len, .len = address.len - start.len};
    return core_str_split_once(host, core_str_from_cstr("/"), &host, NULL) && host.len > 0;
}

static bool sound_hash(const uint8_t *hash) {
    static const uint8_t none[SCREENASKS_HASH_BYTES];
    return memcmp(hash, none, sizeof none) != 0;
}

bool newmark_sound(const newmark_change *change) {
    if (change->question == 0 || change->person == 0 || change->state > NEWMARK_STOPPED) return false;
    if (!sound_hash(change->shown) || !sound_words(change->says, NEWMARK_SAYS_MAX)) return false;
    return sound_places(change) && sound_address(change->elsewhere);
}
