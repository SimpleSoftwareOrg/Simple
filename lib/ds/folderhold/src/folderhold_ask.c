#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/ds/folderhold/folderhold.h"
#include "lib/ds/folderhold/src/folderhold_internal.h"

bool folderhold_known(folderhold_kind kind) {
    return kind == FOLDERHOLD_RESERVED || kind == FOLDERHOLD_EXPECTED;
}

static folderhold_answer check_shape(const folderhold_wish *wish) {
    if (wish->owner == 0) return (folderhold_answer){.rc = FOLDERHOLD_NO_OWNER};
    if (!folderhold_known(wish->kind)) return (folderhold_answer){.rc = FOLDERHOLD_UNKNOWN_KIND};
    if (wish->count == 0 || wish->count > FOLDERHOLD_PATHS_MOST) return (folderhold_answer){.rc = FOLDERHOLD_BAD_COUNT};
    for (uint32_t index = 0; index < wish->count; index++) {
        if (!folderhold_sound(wish->paths[index])) return (folderhold_answer){.rc = FOLDERHOLD_BAD_PATH, .index = index};
    }
    return (folderhold_answer){.rc = FOLDERHOLD_TAKEN};
}

/* Two paths can only meet when the last byte of the shorter one stands in both; this turns most rows away for a few instructions each. */
static bool may_meet(const folderhold_row *row, core_str_t path) {
    size_t shorter = row->length < path.len ? row->length : path.len;
    return shorter == 0 || row->path[shorter - 1] == path.ptr[shorter - 1];
}

static const folderhold_row *holder_of(const folderhold *book, uint64_t owner, core_str_t path) {
    for (uint32_t index = 0; index < book->count; index++) {
        const folderhold_row *row = &book->rows[index];
        if (row->owner == owner || (row->kinds & FOLDERHOLD_RESERVED) == 0 || !may_meet(row, path)) continue;
        if (folderhold_meet(folderhold_path_of(row), path)) return row;
    }
    return NULL;
}

static folderhold_answer first_held(const folderhold *book, const folderhold_wish *wish) {
    for (uint32_t index = 0; index < wish->count; index++) {
        const folderhold_row *row = holder_of(book, wish->owner, wish->paths[index]);
        if (row == NULL) continue;
        return (folderhold_answer){.owner = row->owner, .path = folderhold_path_of(row), .rc = FOLDERHOLD_HELD, .index = index};
    }
    return (folderhold_answer){.rc = FOLDERHOLD_TAKEN};
}

static bool stands_before(const folderhold_wish *wish, uint32_t index) {
    for (uint32_t earlier = 0; earlier < index; earlier++) {
        if (core_str_eq(wish->paths[earlier], wish->paths[index])) return true;
    }
    return false;
}

static uint32_t new_rows(const folderhold *book, const folderhold_wish *wish) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < wish->count; index++) {
        bool known = folderhold_index_of(book, wish->owner, wish->paths[index]) < book->count;
        if (!known && !stands_before(wish, index)) count++;
    }
    return count;
}

folderhold_answer folderhold_ask(const folderhold *book, const folderhold_wish *wish) {
    folderhold_answer answer = check_shape(wish);
    if (answer.rc != FOLDERHOLD_TAKEN) return answer;
    if (wish->kind == FOLDERHOLD_RESERVED) answer = first_held(book, wish);
    if (answer.rc != FOLDERHOLD_TAKEN) return answer;
    uint32_t room = FOLDERHOLD_ROWS - book->count;
    if (wish->count > room && new_rows(book, wish) > room) answer.rc = FOLDERHOLD_FULL;
    return answer;
}
