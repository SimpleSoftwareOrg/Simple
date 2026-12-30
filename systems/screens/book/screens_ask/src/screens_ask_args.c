#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/narrow.h"
#include "lib/view/screendoc/screendoc.h"
#include "systems/screens/book/screens_ask/src/screens_ask_part.h"

enum { NAME_MOST = 24, FIRST_PRINTED = 0x20, DELETE = 0x7f };

void screens_ask_known(screens_ask_run *run, const char *const *names, uint8_t count) {
    const args_keys keys = {.names = names, .count = count, .echo = ARGS_ECHO_MARK_CUT, .before = "unknown argument: ",
                            .after = ". Nothing changed."};
    args_known(&run->reader, &keys);
}

bool screens_ask_kind(screens_ask_run *run, bool needed, uint8_t *kind) {
    static const args_field field = {.name = "kind", .wrong = "kind is block or page."};
    core_str_t word;
    args_rc got = args_string(&run->reader, &field, &word);
    *kind = 0;
    if (got == ARGS_ABSENT && needed) screens_ask_refuse(run, "kind is missing: block or page.");
    if (got != ARGS_GIVEN) return got == ARGS_ABSENT && !needed;
    if (core_str_eq(word, core_str_from_cstr("block"))) *kind = SCREENBOOK_BLOCK;
    if (core_str_eq(word, core_str_from_cstr("page"))) *kind = SCREENBOOK_PAGE;
    if (*kind == 0) screens_ask_refuse(run, "kind is block or page.");
    return *kind != 0;
}

bool screens_ask_name(screens_ask_run *run, screenbook_name *name) {
    static const args_field field = {.name = "name", .missing = "name is missing, such as month.", .wrong = "name is a text."};
    *name = (screenbook_name){.whose = SCREENBOOK_THE_CLUB};
    if (!screens_ask_kind(run, true, &name->kind) || args_string(&run->reader, &field, &name->name) != ARGS_GIVEN) return false;
    if (screendoc_name_sound(name->name, NAME_MOST)) return true;
    screens_ask_refuse(run, "name is 1 to 24 small letters, digits and _, with a letter first and no _ at the end.");
    return false;
}

args_rc screens_ask_count(screens_ask_run *run, const args_field *field, uint32_t *count) {
    uint64_t value = 0;
    uint32_t narrowed = 0;
    args_rc got = args_u64(&run->reader, field, &value);
    if (got == ARGS_GIVEN && !core_narrow_u32(value, &narrowed)) {
        screens_ask_refuse(run, field->wrong);
        *count = 0;
        return ARGS_FAILED;
    }
    *count = got == ARGS_GIVEN ? narrowed : 0;
    return got;
}

bool screens_ask_flag(screens_ask_run *run, const char *name) {
    const args_field field = {.name = name, .wrong = "confirm and built_in are true or false."};
    bool value = false;
    return args_bool(&run->reader, &field, &value) == ARGS_GIVEN && value;
}

static bool one_sentence(core_str_t words) {
    for (size_t place = 0; place < words.len; place++) {
        unsigned char byte = (unsigned char)words.ptr[place];
        if (byte < FIRST_PRINTED || byte == DELETE) return false;
    }
    return words.len <= SCREENBOOK_REASON_BYTES;
}

core_str_t screens_ask_why(screens_ask_run *run, const char *missing) {
    const args_field field = {.name = "reason", .missing = missing, .wrong = "reason is a text."};
    core_str_t words = {0};
    if (args_string(&run->reader, &field, &words) != ARGS_GIVEN) return (core_str_t){0};
    if (!one_sentence(words)) screens_ask_refuse(run, "reason is one line of at most 200 bytes. Nothing changed.");
    if (missing != NULL && words.len == 0) screens_ask_refuse(run, missing);
    return words;
}
