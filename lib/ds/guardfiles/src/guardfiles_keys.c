#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/parse.h"
#include "lib/base/core/str.h"
#include "lib/ds/guardfiles/src/guardfiles_internal.h"

#define PIECE(text) {(text), sizeof(text) - 1}

typedef struct guardfiles_named {
    core_str_t name;
    core_str_t table;
    core_str_t key;
    guardfiles_direction direction;
} guardfiles_named;

static const core_str_t is_sign = PIECE("=");
static const core_str_t star = PIECE("*");
static const core_str_t directions[] = {
    [GUARDFILES_OPEN] = PIECE("open"), [GUARDFILES_SHUT] = PIECE("shut"), [GUARDFILES_FREE] = PIECE("free")};

bool guardfiles_blank(char byte) {
    return byte == ' ' || byte == '\t';
}

bool guardfiles_next_word(core_str_t *rest, core_str_t *word) {
    size_t size = 0;
    *rest = core_str_trim(*rest);
    while (size < rest->len && !guardfiles_blank(rest->ptr[size])) size++;
    *word = (core_str_t){rest->ptr, size};
    *rest = (core_str_t){size == 0 ? rest->ptr : rest->ptr + size, rest->len - size};
    return size != 0;
}

bool guardfiles_digit(char byte) {
    unsigned char code = (unsigned char)byte;
    return code >= '0' && code <= '9';
}

bool guardfiles_bare(char byte) {
    unsigned char lower = (unsigned char)core_ascii_lower(byte);
    return guardfiles_digit(byte) || (lower >= 'a' && lower <= 'z') || byte == '_' || byte == '-';
}

static bool all_bare(core_str_t text, bool dots) {
    for (size_t index = 0; index < text.len; index++) {
        if (!guardfiles_bare(text.ptr[index]) && !(dots && text.ptr[index] == '.')) return false;
    }
    return true;
}

static void split_name(guardfiles_named *named) {
    size_t dot = named->name.len;
    while (dot > 0 && named->name.ptr[dot - 1] != '.') dot--;
    named->table = (core_str_t){named->name.ptr, dot == 0 ? 0 : dot - 1};
    named->key = (core_str_t){named->name.ptr + dot, named->name.len - dot};
}

static bool read_named(core_str_t word, guardfiles_named *named) {
    core_str_t direction;
    if (!core_str_split_once(word, is_sign, &named->name, &direction)) return false;
    split_name(named);
    if (named->key.len == 0 || !all_bare(named->table, true)) return false;
    if (!core_str_eq(named->key, star) && !all_bare(named->key, false)) return false;
    for (named->direction = GUARDFILES_OPEN; named->direction <= GUARDFILES_FREE; named->direction++) {
        if (core_str_eq(direction, directions[named->direction])) return true;
    }
    return false;
}

static uint32_t times_named(core_str_t keys, core_str_t name) {
    guardfiles_named named;
    core_str_t word;
    uint32_t times = 0;
    while (guardfiles_next_word(&keys, &word)) {
        if (read_named(word, &named) && core_str_eq(named.name, name)) times++;
    }
    return times;
}

bool guardfiles_known_keys(core_str_t keys) {
    guardfiles_named named;
    core_str_t rest = keys;
    core_str_t word;
    while (guardfiles_next_word(&rest, &word)) {
        if (!read_named(word, &named) || times_named(keys, named.name) != 1) return false;
    }
    return true;
}

guardfiles_direction guardfiles_direction_of(core_str_t keys, core_str_t table, core_str_t key) {
    guardfiles_direction whole = GUARDFILES_NO_DIRECTION;
    guardfiles_named named;
    core_str_t word;
    while (guardfiles_next_word(&keys, &word)) {
        if (!read_named(word, &named) || !core_str_eq(named.table, table)) continue;
        if (core_str_eq(named.key, key)) return named.direction;
        if (core_str_eq(named.key, star)) whole = named.direction;
    }
    return whole;
}
