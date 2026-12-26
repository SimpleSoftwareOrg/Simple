#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/ds/relline/relline.h"
#include "lib/ds/relline/src/relline_internal.h"

static bool put(const relline_release *release, const relline_release *other, relline_list *list) {
    for (uint32_t index = 0; index < release->change_count; index++) {
        const relline_change *change = &release->changes[index];
        if (relline_holds(other, change)) continue;
        if (list->count == list->room) return false;
        list->rows[list->count] = *change;
        list->count++;
    }
    return true;
}

static relline_rc walk(const relline *line, uint32_t before, uint32_t after, relline_difference *difference) {
    const relline_release *left = relline_find(line, before);
    const relline_release *right = relline_find(line, after);
    if (left == NULL || right == NULL) return RELLINE_NO_SUCH_RELEASE;
    while (before != after) {
        bool back = before > after;
        const relline_release *release = relline_find(line, back ? before : after);
        if (release == NULL) return RELLINE_NOT_KEPT;
        if (!put(release, back ? right : left, back ? &difference->lost : &difference->gained)) return RELLINE_NO_ROOM;
        if (back) before = release->from;
        else after = release->from;
    }
    return RELLINE_DONE;
}

static void clear(relline_difference *difference) {
    difference->gained.count = 0;
    difference->lost.count = 0;
}

relline_rc relline_between(const relline *line, uint32_t before, uint32_t after, relline_difference *difference) {
    relline_rc rc;
    clear(difference);
    rc = walk(line, before, after, difference);
    if (rc != RELLINE_DONE) clear(difference);
    return rc;
}
