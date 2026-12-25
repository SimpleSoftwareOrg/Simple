#include <string.h>

#include "lib/base/core/parse.h"
#include "lib/fmt/jutf8/jutf8.h"
#include "lib/fmt/worknote/src/worknote_internal.h"

enum { FIRST_SHOWN = 0x20, DELETE_SIGN = 0x7F, DIGEST_SIGNS = 64, COMMIT_LEAST = 7 };

static const char *const field_names[WORKNOTE_FIELDS] = {
    [WORKNOTE_WHOLE] = "note",    [WORKNOTE_WHAT] = "what", [WORKNOTE_WHY] = "why",     [WORKNOTE_REJECTED] = "rejected",
    [WORKNOTE_CLAIMS] = "claims", [WORKNOTE_SAYS] = "says", [WORKNOTE_QUOTE] = "quote", [WORKNOTE_SOURCE] = "source",
    [WORKNOTE_PLACE] = "place"};

static const char ask_text[] =
    "Before you end, write the file note.json: one JSON object of at most 8192 bytes, without tabs. A text that is too long is refused, never cut.\n"
    "\"what\" (needed, at most 1000 bytes): what you did. \"why\" (needed, at most 1000 bytes): the reason for it.\n"
    "\"rejected\" (at most 6 texts of 300 bytes): what you tried or thought of and did not take, each with its reason.\n"
    "\"claims\" (at most 3): \"says\" and \"quote\", at most 300 bytes each. Copy the quote word for word; it needs at least 12 letters or digits.\n"
    "\"source\" is the digest of a stored text or folder/file@commit; \"place\" is the byte where the quote begins, 0 when you do not know it.\n"
    "{\"what\": \"The door list keeps its order after a restart.\", \"why\": \"Guests stood in another order after each restart.\", "
    "\"rejected\": [\"Sorting in the page: every page would need it.\"], \"claims\": [{\"says\": \"The order was never promised.\", "
    "\"quote\": \"rows come in no fixed order\", \"source\": \"lib/door/README.md@4b1d4b1d4b1d\", \"place\": 0}]}\n";

const char *worknote_field_name(worknote_field field) {
    return field < WORKNOTE_FIELDS ? field_names[field] : field_names[WORKNOTE_WHOLE];
}

const char *worknote_ask(void) {
    return ask_text;
}

static bool is_shown(const unsigned char *bytes, size_t length, size_t place, size_t size) {
    if (size == 1) return bytes[place] == '\n' || (bytes[place] >= FIRST_SHOWN && bytes[place] != DELETE_SIGN);
    return size != 0 && (!json_utf8_hidden(bytes + place, size) || json_utf8_in_emoji(bytes, length, place));
}

worknote_fault worknote_text_fault(core_str_t text) {
    const unsigned char *bytes = (const unsigned char *)text.ptr;
    size_t place = 0;
    while (place < text.len) {
        size_t size = json_utf8_seq_len(bytes + place, text.len - place);
        if (!is_shown(bytes, text.len, place, size)) return WORKNOTE_BAD_SIGN;
        place += size;
    }
    return core_str_trim(text).len == 0 ? WORKNOTE_MISSING : WORKNOTE_GOOD;
}

static bool is_hex(core_str_t text) {
    for (size_t place = 0; place < text.len; place++) {
        if (text.ptr[place] == '\0' || strchr("0123456789abcdef", text.ptr[place]) == NULL) return false;
    }
    return true;
}

static bool part_valid(core_str_t part) {
    for (size_t place = 0; place < part.len; place++) {
        unsigned char sign = (unsigned char)part.ptr[place];
        if (sign <= FIRST_SHOWN || sign >= DELETE_SIGN) return false;
    }
    return part.len != 0 && !core_str_eq(part, core_str_from_cstr(".")) && !core_str_eq(part, core_str_from_cstr(".."));
}

static bool path_valid(core_str_t path) {
    core_str_t rest = path;
    core_str_t part;
    bool more = true;
    while (more) {
        more = core_str_split_once(rest, core_str_from_cstr("/"), &part, &rest);
        if (!part_valid(part)) return false;
    }
    return true;
}

bool worknote_source_valid(core_str_t source) {
    core_str_t commit;
    size_t mark = source.len;
    if (source.len == DIGEST_SIGNS && is_hex(source)) return true;
    while (mark > 0 && source.ptr[mark - 1u] != '@') mark--;
    if (mark == 0) return false;
    commit = (core_str_t){source.ptr + mark, source.len - mark};
    if (commit.len < COMMIT_LEAST || commit.len > DIGEST_SIGNS || !is_hex(commit)) return false;
    return path_valid((core_str_t){source.ptr, mark - 1u});
}

bool worknote_place_of(core_str_t number, uint32_t *place) {
    uint64_t value = 0;
    if (!core_parse_u64(number, &value) || value > UINT32_MAX) return false;
    *place = value & UINT32_MAX;
    return true;
}
