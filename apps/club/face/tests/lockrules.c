#include "apps/club/face/tests/lockrules.h"

#include <stddef.h>
#include <stdint.h>

enum { FACELOCK_FIELDS = 4, FACELOCK_NUMBER_MAX = 65535 };

typedef struct facelock_family {
    core_str_t name;
    uint32_t first;
    uint32_t last;
} facelock_family;

typedef struct facelock_entry {
    core_str_t kind;
    core_str_t family;
    core_str_t name;
    uint32_t number;
} facelock_entry;

typedef struct facelock_book {
    facelock_family families[FACELOCK_FAMILIES_MAX];
    facelock_entry entries[FACELOCK_ENTRIES_MAX];
    uint32_t family_count;
    uint32_t entry_count;
} facelock_book;

static facelock_book g_book;

static bool facelock_next_line(core_str_t *rest, core_str_t *line) {
    core_str_t tail = {NULL, 0};
    if (!core_str_split_once(*rest, core_str_from_cstr("\n"), line, &tail)) {
        return false;
    }
    *rest = tail;
    return true;
}

static bool facelock_fields(core_str_t line, core_str_t *fields) {
    core_str_t tail = line;
    for (uint32_t index = 0; index + 1 < FACELOCK_FIELDS; index++) {
        if (!core_str_split_once(tail, core_str_from_cstr(" "), &fields[index], &tail)) {
            return false;
        }
    }
    fields[FACELOCK_FIELDS - 1u] = tail;
    return core_str_find(tail, core_str_from_cstr(" ")) == CORE_NPOS;
}

static bool facelock_number(core_str_t text, uint32_t *out) {
    uint32_t value = 0;
    if (text.len == 0 || text.len > 5 || text.ptr[0] == '0') {
        return false;
    }
    for (size_t index = 0; index < text.len; index++) {
        unsigned char byte = (unsigned char)text.ptr[index];
        if (byte < '0' || byte > '9') {
            return false;
        }
        value = value * 10u + (uint32_t)(byte - (unsigned char)'0');
    }
    *out = value;
    return value <= FACELOCK_NUMBER_MAX;
}

static bool facelock_name_byte(unsigned char byte, size_t index) {
    if (byte >= 'a' && byte <= 'z') {
        return true;
    }
    return index > 0 && ((byte >= '0' && byte <= '9') || byte == '_');
}

static bool facelock_name(core_str_t name) {
    if (name.len == 0 || name.len > FACELOCK_NAME_MAX) {
        return false;
    }
    for (size_t index = 0; index < name.len; index++) {
        if (!facelock_name_byte((unsigned char)name.ptr[index], index)) {
            return false;
        }
    }
    return true;
}

static bool facelock_two_underscores(core_str_t name) {
    return core_str_find(name, core_str_from_cstr("__")) != CORE_NPOS;
}

static bool facelock_source_name(core_str_t name) {
    core_str_t part = {NULL, 0};
    core_str_t tail = {NULL, 0};
    core_str_t rest = name;
    if (name.len > FACELOCK_NAME_MAX) {
        return false;
    }
    while (core_str_split_once(rest, core_str_from_cstr("."), &part, &tail)) {
        if (!facelock_name(part)) {
            return false;
        }
        rest = tail;
    }
    return facelock_name(rest);
}

static bool facelock_entry_name(core_str_t kind, core_str_t name) {
    if (facelock_two_underscores(name)) {
        return false;
    }
    if (core_str_eq(kind, core_str_from_cstr("source"))) {
        return facelock_source_name(name);
    }
    return facelock_name(name);
}

static bool facelock_copy_sign(core_str_t name) {
    if (name.len < 2 || name.ptr[name.len - 2] != '_') {
        return false;
    }
    unsigned char last = (unsigned char)name.ptr[name.len - 1];
    return last >= (unsigned char)'0' && last <= (unsigned char)'9';
}

static bool facelock_kept_block(core_str_t kind, core_str_t name) {
    return core_str_eq(kind, core_str_from_cstr("block")) && core_str_eq(name, core_str_from_cstr("my_shifts"));
}

static bool facelock_reserved_word(core_str_t kind, core_str_t name) {
    static const char *const words[] = {"new", "first", "all", "list"};
    static const char *const beginnings[] = {"my_", "list_", "all_", "club_"};
    for (size_t index = 0; index < sizeof words / sizeof words[0]; index++) {
        if (core_str_eq(name, core_str_from_cstr(words[index]))) {
            return true;
        }
    }
    for (size_t index = 0; index < sizeof beginnings / sizeof beginnings[0]; index++) {
        if (core_str_starts_with(name, core_str_from_cstr(beginnings[index]))) {
            return true;
        }
    }
    return core_str_eq(name, core_str_from_cstr("menu")) && core_str_eq(kind, core_str_from_cstr("block"));
}

static bool facelock_reserved(core_str_t kind, core_str_t name) {
    bool block = core_str_eq(kind, core_str_from_cstr("block"));
    if (!block && !core_str_eq(kind, core_str_from_cstr("page"))) {
        return false;
    }
    if (facelock_kept_block(kind, name)) return false;
    return facelock_reserved_word(kind, name) || (block && facelock_copy_sign(name));
}

static bool facelock_kind(core_str_t kind) {
    static const char *const kinds[] = {"block", "page", "setting", "source"};
    for (size_t index = 0; index < sizeof kinds / sizeof kinds[0]; index++) {
        if (core_str_eq(kind, core_str_from_cstr(kinds[index]))) {
            return true;
        }
    }
    return false;
}

static facelock_verdict facelock_add_family(const core_str_t *fields) {
    facelock_family family = {fields[1], 0, 0};
    if (!facelock_name(family.name) || !facelock_number(fields[2], &family.first) ||
        !facelock_number(fields[3], &family.last) || family.first > family.last) {
        return FACELOCK_E_LINE;
    }
    if (g_book.family_count >= FACELOCK_FAMILIES_MAX) {
        return FACELOCK_E_FULL;
    }
    g_book.families[g_book.family_count] = family;
    g_book.family_count++;
    return FACELOCK_OK;
}

static facelock_verdict facelock_add_entry(const core_str_t *fields) {
    facelock_entry entry = {fields[0], fields[1], fields[3], 0};
    if (!facelock_kind(entry.kind) || !facelock_name(entry.family) || !facelock_entry_name(entry.kind, entry.name) ||
        !facelock_number(fields[2], &entry.number)) {
        return FACELOCK_E_LINE;
    }
    if (facelock_reserved(entry.kind, entry.name)) {
        return FACELOCK_E_RESERVED;
    }
    if (g_book.entry_count >= FACELOCK_ENTRIES_MAX) {
        return FACELOCK_E_FULL;
    }
    g_book.entries[g_book.entry_count] = entry;
    g_book.entry_count++;
    return FACELOCK_OK;
}

static facelock_verdict facelock_read(core_str_t text) {
    core_str_t line = {NULL, 0};
    core_str_t fields[FACELOCK_FIELDS];
    facelock_verdict verdict = FACELOCK_OK;
    g_book.family_count = 0;
    g_book.entry_count = 0;
    while (verdict == FACELOCK_OK && facelock_next_line(&text, &line)) {
        if (!facelock_fields(line, fields)) {
            return FACELOCK_E_LINE;
        }
        bool is_family = core_str_eq(fields[0], core_str_from_cstr("family"));
        verdict = is_family ? facelock_add_family(fields) : facelock_add_entry(fields);
    }
    if (verdict != FACELOCK_OK) {
        return verdict;
    }
    return text.len == 0 ? FACELOCK_OK : FACELOCK_E_LINE;
}

static facelock_verdict facelock_families(void) {
    for (uint32_t index = 0; index < g_book.family_count; index++) {
        const facelock_family *one = &g_book.families[index];
        for (uint32_t before = 0; before < index; before++) {
            const facelock_family *other = &g_book.families[before];
            if (one->first <= other->last && other->first <= one->last) {
                return FACELOCK_E_OVERLAP;
            }
        }
    }
    return FACELOCK_OK;
}

static facelock_verdict facelock_in_family(core_str_t name, uint32_t number) {
    facelock_verdict verdict = FACELOCK_E_FAMILY;
    for (uint32_t index = 0; index < g_book.family_count; index++) {
        const facelock_family *family = &g_book.families[index];
        if (!core_str_eq(family->name, name)) {
            continue;
        }
        if (number >= family->first && number <= family->last) {
            return FACELOCK_OK;
        }
        verdict = FACELOCK_E_RANGE;
    }
    return verdict;
}

static facelock_verdict facelock_unique(uint32_t index) {
    const facelock_entry *one = &g_book.entries[index];
    for (uint32_t before = 0; before < index; before++) {
        const facelock_entry *other = &g_book.entries[before];
        if (!core_str_eq(one->kind, other->kind)) {
            continue;
        }
        if (one->number == other->number) {
            return FACELOCK_E_NUMBER;
        }
        if (core_str_eq(one->name, other->name)) {
            return FACELOCK_E_NAME;
        }
    }
    return FACELOCK_OK;
}

static facelock_verdict facelock_entries(void) {
    facelock_verdict verdict = FACELOCK_OK;
    for (uint32_t index = 0; verdict == FACELOCK_OK && index < g_book.entry_count; index++) {
        const facelock_entry *entry = &g_book.entries[index];
        verdict = facelock_in_family(entry->family, entry->number);
        if (verdict == FACELOCK_OK) {
            verdict = facelock_unique(index);
        }
    }
    return verdict;
}

facelock_verdict facelock_check(core_str_t text) {
    facelock_verdict verdict = facelock_read(text);
    if (verdict == FACELOCK_OK) {
        verdict = facelock_families();
    }
    return verdict == FACELOCK_OK ? facelock_entries() : verdict;
}

static bool facelock_has_line(core_str_t text, core_str_t wanted) {
    core_str_t line = {NULL, 0};
    while (facelock_next_line(&text, &line)) {
        if (core_str_eq(line, wanted)) {
            return true;
        }
    }
    return false;
}

static bool facelock_covers(core_str_t whole, core_str_t part) {
    core_str_t line = {NULL, 0};
    while (facelock_next_line(&part, &line)) {
        if (!facelock_has_line(whole, line)) {
            return false;
        }
    }
    return true;
}

facelock_verdict facelock_same(core_str_t lock, core_str_t held) {
    if (!facelock_covers(lock, held)) {
        return FACELOCK_E_MISSING;
    }
    if (!facelock_covers(held, lock)) {
        return FACELOCK_E_EXTRA;
    }
    return core_str_eq(lock, held) ? FACELOCK_OK : FACELOCK_E_ORDER;
}
