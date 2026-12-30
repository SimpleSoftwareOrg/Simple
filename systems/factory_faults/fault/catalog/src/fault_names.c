#include <stddef.h>

#include "lib/fmt/jutf8/jutf8.h"
#include "lib/fmt/nameno/nameno.h"
#include "systems/factory_faults/fault/catalog/fault_sound.h"

enum { FIRST_PRINTED = 0x20, DELETE = 0x7F };

static bool in_a_word(unsigned char letter) {
    return (letter >= 'a' && letter <= 'z') || (letter >= '0' && letter <= '9') || letter == '-';
}

static bool is_name_of_kind(core_str_t name) {
    if (name.len == 0 || name.len > FAULT_NAME_MOST) return false;
    bool after_blank = true;
    for (size_t place = 0; place < name.len; place++) {
        bool blank = name.ptr[place] == ' ';
        if (blank ? after_blank : !in_a_word((unsigned char)name.ptr[place])) return false;
        after_blank = blank;
    }
    return !after_blank;
}

static bool is_name_of_check(core_str_t name) {
    const unsigned char *bytes = (const unsigned char *)name.ptr;
    size_t place = 0;
    if (name.len == 0 || name.len > FAULT_CHECK_NAME_MOST) return false;
    while (place < name.len) {
        size_t length = json_utf8_seq_len(bytes + place, name.len - place);
        if (length == 0 || bytes[place] < FIRST_PRINTED || bytes[place] == DELETE) return false;
        place += length;
    }
    return core_str_find(name, core_str_from_cstr("//")) == CORE_NPOS;
}

bool fault_kind_number(core_str_t name, uint64_t *kind) {
    *kind = 0;
    return is_name_of_kind(name) && nameno_cause(name, kind);
}

bool fault_check_number(core_str_t name, uint64_t *check) {
    *check = 0;
    return is_name_of_check(name) && nameno_check(name, check);
}
