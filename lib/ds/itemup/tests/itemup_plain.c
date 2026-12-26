#include "lib/ds/itemup/tests/itemup_plain.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/ds/itemup/itemup.h"

typedef struct plain_answer {
    itemup_word word;
    uint32_t level;
    uint32_t ups;
    itemup_act acts[ITEMUP_PLAIN_ROOM];
    bool waits[ITEMUP_PLAIN_ROOM];
} plain_answer;

static plain_answer g_wanted;
static plain_answer g_told;

bool itemup_plain_in(const itemup_plain *plain, uint32_t seq, uint32_t branch) {
    while (seq != 0 && seq != branch) seq = plain->parent[seq];
    return seq != 0;
}

bool itemup_plain_left(const itemup_plain *plain, uint32_t seq) {
    for (; seq != 0; seq = plain->parent[seq]) {
        if (plain->left[plain->name[seq]]) return true;
    }
    return false;
}

bool itemup_plain_touched(const itemup_plain *plain, uint32_t seq) {
    uint32_t name = plain->name[seq];
    return plain->other_events[name] || plain->on_changed[name] || itemup_plain_left(plain, seq);
}

static bool finished(itembook_how how) {
    return how == ITEMBOOK_DONE || how == ITEMBOOK_APPROVED || how == ITEMBOOK_ALREADY_DONE;
}

static void stand_still(const itemup_plain *plain, uint32_t top) {
    for (uint32_t seq = 1; seq < ITEMUP_PLAIN_ROOM; seq++) {
        if (plain->there[seq] && plain->how[seq] == ITEMBOOK_OPEN && itemup_plain_in(plain, seq, plain->item)) {
            g_wanted.acts[seq] = ITEMUP_PAUSES;
        }
    }
    for (uint32_t seq = plain->item; seq != plain->parent[top]; seq = plain->parent[seq]) g_wanted.acts[seq] = ITEMUP_PAUSES;
}

static void want_up(const itemup_plain *plain) {
    uint32_t above = plain->parent[plain->level];
    bool asks = above == 0 || plain->ups >= 3;
    g_wanted.word = asks ? ITEMUP_ASKS : ITEMUP_GOES_UP;
    g_wanted.level = asks ? plain->level : above;
    g_wanted.ups = asks ? plain->ups : plain->ups + 1;
    stand_still(plain, plain->level);
    if (!asks) g_wanted.acts[above] = ITEMUP_DESIGNS_AGAIN;
}

static uint32_t lowest(const itemup_plain *plain) {
    uint32_t found = plain->item;
    bool helped = plain->other_change;
    for (uint32_t seq = 1; seq < ITEMUP_PLAIN_ROOM; seq++) {
        if (plain->there[seq] && itemup_plain_in(plain, seq, plain->item) && itemup_plain_touched(plain, seq)) helped = true;
    }
    if (helped) return found;
    for (found = plain->parent[found]; found != plain->level; found = plain->parent[found]) {
        if (itemup_plain_touched(plain, found)) return found;
    }
    return found;
}

static bool open_one_takes(const itemup_plain *plain, uint32_t name) {
    for (uint32_t seq = 1; name != 0 && seq < ITEMUP_PLAIN_ROOM; seq++) {
        if (!plain->there[seq] || plain->name[seq] != name || plain->how[seq] != ITEMBOOK_OPEN) continue;
        if (itemup_plain_touched(plain, seq) && !itemup_plain_left(plain, seq)) return true;
    }
    return false;
}

static void want_item(const itemup_plain *plain, uint32_t seq) {
    bool touched = itemup_plain_touched(plain, seq);
    itemup_act act = touched ? ITEMUP_CHECKS_AGAIN : ITEMUP_NOTHING;
    bool closed = plain->how[seq] != ITEMBOOK_OPEN;
    if (closed) act = touched && finished(plain->how[seq]) && !open_one_takes(plain, plain->name[seq]) ? ITEMUP_GETS_REPAIR : ITEMUP_NOTHING;
    if (!closed && itemup_plain_left(plain, seq)) act = ITEMUP_IS_GONE;
    if (seq == plain->level) act = plain->on_person[plain->name[seq]] ? ITEMUP_GOES_ON : ITEMUP_NOTHING;
    g_wanted.acts[seq] = act;
}

static bool stood_still(const itemup_plain *plain, uint32_t seq) {
    if (!plain->there[seq] || plain->how[seq] != ITEMBOOK_OPEN || seq == plain->level) return false;
    if (!itemup_plain_in(plain, seq, plain->level)) return false;
    return itemup_plain_in(plain, seq, plain->item) || itemup_plain_in(plain, plain->item, seq);
}

static void want_moving(const itemup_plain *plain) {
    for (uint32_t seq = 1; seq < ITEMUP_PLAIN_ROOM; seq++) {
        if (stood_still(plain, seq) && g_wanted.acts[seq] == ITEMUP_NOTHING) g_wanted.acts[seq] = ITEMUP_GOES_ON;
    }
    if (g_wanted.level == plain->item && g_wanted.acts[plain->item] == ITEMUP_GOES_ON) g_wanted.acts[plain->item] = ITEMUP_CHECKS_AGAIN;
}

static void want_down(const itemup_plain *plain, uint32_t down) {
    g_wanted.word = down == plain->item ? ITEMUP_SETTLED : ITEMUP_COMES_DOWN;
    g_wanted.level = down;
    g_wanted.ups = plain->ups;
    for (uint32_t seq = 1; seq < ITEMUP_PLAIN_ROOM; seq++) {
        if (plain->there[seq]) want_item(plain, seq);
    }
    want_moving(plain);
    if (down == plain->item) return;
    stand_still(plain, down);
    g_wanted.acts[down] = ITEMUP_DESIGNS_AGAIN;
}

static void want(const itemup_plain *plain) {
    uint32_t down = plain->redesigned ? lowest(plain) : plain->level;
    memset(&g_wanted, 0, sizeof g_wanted);
    if (down == plain->level) {
        want_up(plain);
        return;
    }
    want_down(plain, down);
    for (uint32_t seq = 1; seq < ITEMUP_PLAIN_ROOM; seq++) {
        g_wanted.waits[seq] = g_wanted.acts[seq] != ITEMUP_NOTHING && plain->on_person[plain->name[seq]];
    }
}

static bool read_answer(const itemup_plain *plain, const itemup_answer *answer) {
    memset(&g_told, 0, sizeof g_told);
    for (uint32_t index = 0; index < answer->count; index++) {
        const itemup_change *change = &answer->changes[index];
        uint64_t seq = change->item.seq;
        if (seq == 0 || seq >= ITEMUP_PLAIN_ROOM || !plain->there[seq]) return false;
        if (g_told.acts[seq] != ITEMUP_NOTHING || change->act == ITEMUP_NOTHING) return false;
        g_told.acts[seq] = change->act;
        g_told.waits[seq] = change->waits_for_person;
    }
    return true;
}

static uint32_t repairs_of(const itemup_plain *plain, const plain_answer *answer, uint32_t name) {
    uint32_t count = 0;
    for (uint32_t seq = 1; seq < ITEMUP_PLAIN_ROOM; seq++) {
        if (plain->there[seq] && plain->name[seq] == name && answer->acts[seq] == ITEMUP_GETS_REPAIR) count++;
    }
    return count;
}

static bool same_repairs(const itemup_plain *plain) {
    for (uint32_t name = 1; name < ITEMUP_PLAIN_ROOM; name++) {
        uint32_t wanted = repairs_of(plain, &g_wanted, name) == 0 ? 0 : 1;
        if (repairs_of(plain, &g_told, name) != wanted) return false;
    }
    return true;
}

static bool same_item(const itemup_plain *plain, uint32_t seq) {
    bool one_of_many = g_wanted.acts[seq] == ITEMUP_GETS_REPAIR && g_told.acts[seq] == ITEMUP_NOTHING && plain->name[seq] != 0;
    if (one_of_many) return true;
    return g_wanted.acts[seq] == g_told.acts[seq] && g_wanted.waits[seq] == g_told.waits[seq];
}

const char *itemup_plain_compare(const itemup_plain *plain, const itemup_answer *answer) {
    want(plain);
    if (!read_answer(plain, answer)) return "an item is named twice or does not exist";
    if (answer->word != g_wanted.word) return "another word";
    if (answer->trouble.item.seq != plain->item || answer->trouble.level.seq != g_wanted.level) return "another level";
    if (answer->trouble.ups != g_wanted.ups) return "another number of times";
    for (uint32_t seq = 1; seq < ITEMUP_PLAIN_ROOM; seq++) {
        if (!same_item(plain, seq)) return "another act";
    }
    return same_repairs(plain) ? NULL : "not one repair for one part";
}
