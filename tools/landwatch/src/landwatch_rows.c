#include <stddef.h>
#include <stdint.h>

#include "tools/landwatch/src/landwatch_internal.h"

enum { MIX = 31 };

static uint32_t slot_of(const landwatch *watch, core_str_t tree) {
    uint64_t mixed = 0;
    uint32_t slot;
    for (size_t place = 0; place < tree.len; place++) mixed = mixed * MIX + (unsigned char)tree.ptr[place];
    slot = mixed & (LANDWATCH_SLOTS - 1u);
    while (watch->slots[slot] != 0 && !core_str_eq(watch->rows[watch->slots[slot] - 1u].tree, tree)) slot = (slot + 1u) % LANDWATCH_SLOTS;
    return slot;
}

landwatch_row *landwatch_find(landwatch *watch, core_str_t tree) {
    uint32_t number = watch->slots[slot_of(watch, tree)];
    return number == 0 ? NULL : &watch->rows[number - 1u];
}

landwatch_row *landwatch_find_or_add(landwatch *watch, core_str_t tree) {
    uint32_t slot = slot_of(watch, tree);
    if (watch->slots[slot] != 0) return &watch->rows[watch->slots[slot] - 1u];
    if (watch->count == LANDWATCH_TREES) return NULL;
    watch->rows[watch->count].tree = tree;
    watch->count++;
    watch->slots[slot] = watch->count;
    return &watch->rows[watch->count - 1u];
}

const char *landwatch_fault_text(landwatch_fault fault) {
    static const char *const texts[] = {
        "nothing is wrong",
        "the last line is cut off",
        "the number of fields is wrong",
        "the tree is not git: and 40 small hex digits",
        "this word is not in the list",
        "the seconds are no whole number up to 4294967295",
        "the first red check does not fit the answer, or holds bytes that cannot be shown",
        "the sentence is empty, too long, or holds bytes that cannot be shown",
        "this tree has a line already",
        "there are more than 8192 trees",
    };
    size_t number = fault;
    return number < sizeof texts / sizeof texts[0] ? texts[number] : "unknown fault";
}
