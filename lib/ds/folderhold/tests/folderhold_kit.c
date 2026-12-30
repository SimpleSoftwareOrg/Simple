#include "lib/ds/folderhold/tests/folderhold_kit.h"

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/ds/folderhold/folderhold.h"

enum { LISTED = FOLDERHOLD_PATHS_MOST + 1, TEXT_BYTES = 16, OWNERS = FOLDERHOLD_ROWS / FOLDERHOLD_PATHS_MOST };

static folderhold g_book;
static folderhold g_before;
static folderhold g_filled;
static core_str_t g_paths[LISTED];
static char g_texts[LISTED][TEXT_BYTES];

folderhold *folderhold_kit_begin(void) {
    memset(&g_book, 0, sizeof g_book);
    return &g_book;
}

static void put_digits(char *text, uint32_t digits, uint32_t number) {
    for (uint32_t place = digits; place > 0; place--) {
        text[place - 1] = "0123456789"[number % 10];
        number /= 10;
    }
    text[digits] = 0;
}

folderhold *folderhold_kit_filled(void) {
    if (g_filled.count == 0) {
        const folderhold *book = folderhold_kit_begin();
        for (uint32_t owner = 1; owner <= OWNERS; owner++) {
            char stem[TEXT_BYTES] = "o";
            put_digits(stem + 1, 3, owner);
            if (folderhold_kit_many(owner, FOLDERHOLD_RESERVED, stem, FOLDERHOLD_PATHS_MOST).rc != FOLDERHOLD_TAKEN) return NULL;
        }
        memcpy(&g_filled, book, sizeof g_filled);
    }
    memcpy(&g_book, &g_filled, sizeof g_book);
    return &g_book;
}

folderhold_answer folderhold_kit_take(uint64_t owner, folderhold_kind kind, const char *path) {
    return folderhold_kit_list(owner, kind, &path, 1);
}

folderhold_answer folderhold_kit_list(uint64_t owner, folderhold_kind kind, const char *const *paths, uint32_t count) {
    for (uint32_t index = 0; index < count; index++) g_paths[index] = core_str_from_cstr(paths[index]);
    return folderhold_take(&g_book, &(folderhold_wish){.owner = owner, .paths = g_paths, .count = count, .kind = kind});
}

folderhold_answer folderhold_kit_many(uint64_t owner, folderhold_kind kind, const char *stem, uint32_t count) {
    size_t length = strlen(stem);
    for (uint32_t index = 0; index < count; index++) {
        memcpy(g_texts[index], stem, length);
        memcpy(g_texts[index] + length, "/p", 2);
        put_digits(g_texts[index] + length + 2, 2, index);
        g_paths[index] = core_str_from_cstr(g_texts[index]);
    }
    return folderhold_take(&g_book, &(folderhold_wish){.owner = owner, .paths = g_paths, .count = count, .kind = kind});
}

static uint32_t held(const folderhold *book, uint64_t owner, uint32_t kinds) {
    uint32_t count = 0;
    for (uint32_t place = 0; place < book->count; place++) {
        if (book->rows[place].owner == owner && (book->rows[place].kinds & kinds) != 0) count++;
    }
    return count;
}

uint32_t folderhold_kit_free(folderhold *book, uint64_t owner) {
    const uint32_t before = held(book, owner, FOLDERHOLD_RESERVED | FOLDERHOLD_EXPECTED);
    folderhold_free(book, owner);
    return before - held(book, owner, FOLDERHOLD_RESERVED | FOLDERHOLD_EXPECTED);
}

uint32_t folderhold_kit_free_kind(folderhold *book, uint64_t owner, folderhold_kind kind) {
    const uint32_t before = held(book, owner, kind);
    folderhold_free_kind(book, owner, kind);
    return before - held(book, owner, kind);
}

uint32_t folderhold_kit_meets(uint64_t owner, const char *path) {
    return folderhold_meets(&g_book, owner, core_str_from_cstr(path));
}

bool folderhold_kit_row_is(uint32_t place, uint64_t owner, uint32_t kinds, const char *path) {
    const folderhold_row *row = &g_book.rows[place];
    core_str_t own = {row->path, row->length};
    return row->owner == owner && row->kinds == kinds && core_str_eq(own, core_str_from_cstr(path));
}

void folderhold_kit_remember(void) {
    memcpy(&g_before, &g_book, sizeof g_before);
}

bool folderhold_kit_unchanged(void) {
    return memcmp(&g_before, &g_book, sizeof g_before) == 0;
}

bool folderhold_kit_zero_from(uint32_t place) {
    const unsigned char *bytes = (const unsigned char *)&g_book.rows[place];
    size_t count = (FOLDERHOLD_ROWS - place) * sizeof g_book.rows[0];
    for (size_t index = 0; index < count; index++) {
        if (bytes[index] != 0) return false;
    }
    return true;
}
