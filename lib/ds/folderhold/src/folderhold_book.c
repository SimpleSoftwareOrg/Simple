#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/ds/folderhold/folderhold.h"
#include "lib/ds/folderhold/src/folderhold_internal.h"

uint32_t folderhold_index_of(const folderhold *book, uint64_t owner, core_str_t path) {
    for (uint32_t index = 0; index < book->count; index++) {
        const folderhold_row *row = &book->rows[index];
        if (row->owner == owner && core_str_eq(folderhold_path_of(row), path)) return index;
    }
    return book->count;
}

static folderhold_row *open_row(folderhold *book, uint64_t owner) {
    uint32_t place = book->count;
    while (place > 0 && book->rows[place - 1].owner != owner) place--;
    if (place == 0) place = book->count;
    memmove(&book->rows[place + 1], &book->rows[place], (book->count - place) * sizeof book->rows[0]);
    book->count++;
    return &book->rows[place];
}

static void enter(folderhold *book, const folderhold_wish *wish, core_str_t path) {
    uint32_t place = folderhold_index_of(book, wish->owner, path);
    folderhold_row *row = &book->rows[place];
    if (place == book->count) {
        row = open_row(book, wish->owner);
        *row = (folderhold_row){.owner = wish->owner, .length = path.len & UINT32_MAX};
        memcpy(row->path, path.ptr, path.len);
    }
    row->kinds |= wish->kind;
}

folderhold_answer folderhold_take(folderhold *book, const folderhold_wish *wish) {
    folderhold_answer answer = folderhold_ask(book, wish);
    if (answer.rc != FOLDERHOLD_TAKEN) return answer;
    for (uint32_t index = 0; index < wish->count; index++) enter(book, wish, wish->paths[index]);
    return answer;
}

uint32_t folderhold_meets(const folderhold *book, uint64_t owner, core_str_t path) {
    uint64_t counted = 0;
    uint32_t count = 0;
    if (!folderhold_sound(path)) return 0;
    for (uint32_t index = 0; index < book->count; index++) {
        const folderhold_row *row = &book->rows[index];
        if (row->owner == owner || row->owner == counted) continue;
        if ((row->kinds & FOLDERHOLD_EXPECTED) == 0 || !folderhold_meet(folderhold_path_of(row), path)) continue;
        counted = row->owner;
        count++;
    }
    return count;
}

static uint32_t take_away(folderhold *book, uint64_t owner, uint32_t kinds) {
    uint32_t kept = 0;
    uint32_t freed = 0;
    for (uint32_t index = 0; index < book->count; index++) {
        folderhold_row *row = &book->rows[index];
        if (row->owner == owner && (row->kinds & kinds) != 0) {
            row->kinds &= ~kinds;
            freed++;
        }
        if (row->kinds == 0) continue;
        if (kept != index) book->rows[kept] = *row;
        kept++;
    }
    memset(&book->rows[kept], 0, (book->count - kept) * sizeof book->rows[0]);
    book->count = kept;
    return freed;
}

uint32_t folderhold_free(folderhold *book, uint64_t owner) {
    return take_away(book, owner, FOLDERHOLD_RESERVED | FOLDERHOLD_EXPECTED);
}

uint32_t folderhold_free_kind(folderhold *book, uint64_t owner, folderhold_kind kind) {
    return folderhold_known(kind) ? take_away(book, owner, kind) : 0;
}
