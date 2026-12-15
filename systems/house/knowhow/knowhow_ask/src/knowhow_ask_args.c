#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/jutf8/jutf8.h"
#include "systems/house/knowhow/knowhow_ask/src/knowhow_ask_glue.h"

enum { CONTROL_LAST = 0x1F, DELETE_BYTE = 0x7F };

static const args_field article_field = {.name = "article", .missing = "article is required",
                                         .wrong = "article must be an article number such as 1234567",
                                         .bad = "article must be an article number such as 1234567", .low = 1, .high = UINT32_MAX};
static const args_field version_field = {.name = "version", .missing = "version is required",
                                         .wrong = "version must be a version number such as 2",
                                         .bad = "version must be a version number such as 2", .low = 1, .high = UINT32_MAX};
static const args_field offset_field = {.name = "offset", .wrong = "offset must be a number from 0 to 60000",
                                        .bad = "offset must be a number from 0 to 60000", .low = 0, .high = KNOWHOW_TEXT_MAX};

static bool byte_allowed(unsigned char byte, bool body) {
    if (byte == '\n' || byte == '\t') return body;
    return byte > CONTROL_LAST && byte != DELETE_BYTE;
}

bool knowhow_ask_text_holds(core_str_t text, bool body) {
    const unsigned char *bytes = (const unsigned char *)text.ptr;
    size_t place = 0;
    if (text.ptr == NULL) return text.len == 0u;
    while (place < text.len) {
        size_t length = json_utf8_seq_len(bytes + place, text.len - place);
        if (length == 0u) return false;
        if (length == 1u && !byte_allowed(bytes[place], body)) return false;
        place += length;
    }
    return true;
}

args_rc knowhow_ask_id(args_reader *reader, const char *name, bool required, uint32_t *value) {
    args_field field = strcmp(name, "version") == 0 ? version_field : article_field;
    uint64_t read = 0;
    args_rc result = ARGS_ABSENT;
    if (!required) field.missing = NULL;
    result = args_u64(reader, &field, &read);
    if (result == ARGS_GIVEN) *value = read & UINT32_MAX;
    return result;
}

args_rc knowhow_ask_offset(args_reader *reader, uint32_t *value) {
    uint64_t read = 0;
    args_rc result = args_u64(reader, &offset_field, &read);
    *value = result == ARGS_GIVEN ? (read & UINT32_MAX) : 0u;
    return result;
}

uint32_t knowhow_ask_boundary(core_str_t text, uint32_t place) {
    const unsigned char *bytes = (const unsigned char *)text.ptr;
    uint32_t place_now = place;
    if (place_now >= text.len) return text.len & UINT32_MAX;
    while (place_now > 0u && (bytes[place_now] & 0xC0u) == 0x80u) place_now--;
    return place_now;
}
