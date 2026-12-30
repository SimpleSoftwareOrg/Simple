#include <string.h>

#include "lib/ds/landline/landline.h"
#include "lib/mod/landing/catalog/tests/landing_fold.h"

static landline line;

static core_str_t word(const char *text) {
    return core_str_from_cstr(text);
}

static bool enter(const landline_fact *fact) {
    landline_rc result = landline_apply(&line, fact);
    return result == LANDLINE_APPLIED || result == LANDLINE_FIRST_ALREADY;
}

static uint32_t next_seat(const landing_fold *fold, uint32_t seat) {
    uint32_t next = 0;
    uint32_t change = 0;
    for (uint32_t index = 0; index < LANDING_FOLD_CHANGES; index++) {
        uint32_t here = fold->changes[index].seat;
        if (here <= seat || (next != 0 && here > next)) continue;
        next = here;
        change = index;
    }
    return change;
}

static bool enter_seats(const landing_fold *fold) {
    uint32_t change = next_seat(fold, 0);
    while (change != 0) {
        const landing_fold_change *one = &fold->changes[change];
        landline_fact fact = {.kind = LANDLINE_JOINED, .seat = one->seat, .change = change, .repair = one->class, .alone = one->alone != 0};
        if (!enter(&fact)) return false;
        change = next_seat(fold, one->seat);
    }
    return true;
}

static uint32_t next_wish(const landing_fold *fold, uint64_t wish) {
    uint32_t change = 0;
    for (uint32_t index = 1; index < LANDING_FOLD_CHANGES; index++) {
        uint64_t here = fold->changes[index].first;
        if (fold->changes[index].seat == 0 || here <= wish) continue;
        if (change == 0 || here < fold->changes[change].first) change = index;
    }
    return change;
}

static bool enter_wishes(const landing_fold *fold) {
    uint32_t change = next_wish(fold, 0);
    while (change != 0) {
        landline_fact fact = {.kind = LANDLINE_PUT_FIRST, .seat = fold->changes[change].seat};
        if (!enter(&fact)) return false;
        change = next_wish(fold, fold->changes[change].first);
    }
    return true;
}

static bool make_line(const landing_fold *fold) {
    landline_fact moved = {.kind = LANDLINE_MAIN_MOVED, .main_number = 1};
    memset(&line, 0, sizeof line);
    return enter(&moved) && enter_seats(fold) && enter_wishes(fold);
}

static void put_change(core_buf_t *into, uint32_t change, uint32_t version) {
    if (core_buf_len(into) != 0) core_buf_put_char(into, ',');
    core_buf_put_u64(into, change);
    core_buf_put_char(into, '.');
    core_buf_put_u64(into, version);
}

static bool tell_line(const landing_fold *fold, core_buf_t *into) {
    if (!make_line(fold)) return false;
    for (uint32_t index = 0; index < line.count; index++) {
        uint32_t change = line.changes[index].change;
        put_change(into, change, fold->changes[change].version);
    }
    if (line.count == 0) core_buf_put_char(into, '-');
    return true;
}

static bool has_yes(const landing_fold *fold, uint32_t change) {
    for (uint32_t index = 0; index < fold->yes_count; index++) {
        const landing_fold_yes *yes = &fold->yeses[index];
        bool read = yes->said.kind == LANDING_AGREES_READ || yes->said.kind == LANDING_AGREES_TAKEN_BACK;
        if (read && yes->taken != 0 && yes->said.change == change && yes->said.version == fold->changes[change].version) return true;
    }
    return false;
}

static bool tell_waiting(const landing_fold *fold, core_buf_t *into) {
    for (uint32_t change = 1; change < LANDING_FOLD_CHANGES; change++) {
        if (fold->changes[change].on_way != 0 && !has_yes(fold, change)) put_change(into, change, fold->changes[change].version);
    }
    if (core_buf_len(into) == 0) core_buf_put_char(into, '-');
    return true;
}

static bool tell_cleared(const landing_fold *fold, core_buf_t *into) {
    uint32_t build = fold->open[0].said.build;
    if (build == 0) return false;
    for (uint32_t index = 0; index < fold->builds[build].told.named; index++) {
        const landing_cleared *cleared = landing_fold_cleared(fold, build, fold->builds[build].reds[index].check);
        if (cleared == NULL) return false;
        if (index != 0) core_buf_put_char(into, ',');
        core_buf_put_u64(into, cleared->check);
        core_buf_put_char(into, ':');
        core_buf_put_u64(into, cleared->why);
    }
    return true;
}

static bool tell_order(const landing_fold *fold, core_buf_t *into) {
    static char room[LANDING_FOLD_ORDER_BYTES];
    core_buf_t order;
    if (!core_buf_init(&order, room, sizeof room) || !landing_fold_order(fold, LANDING_LINE_LATEST, &order)) return false;
    core_buf_put_u64(into, fold->open[0].said.landing);
    return true;
}

static bool tell_place(const landing_fold *fold, core_str_t what, core_buf_t *into) {
    static const char *const ways[] = {"not told", "open", "repairs", "shut"};
    if (core_str_eq(what, word("latest"))) core_buf_put_u64(into, fold->latest.landing);
    if (core_str_eq(what, word("good"))) core_buf_put_u64(into, fold->good.landing);
    if (core_str_eq(what, word("good")) && fold->good.doubted != 0) core_buf_put_char(into, '?');
    if (core_str_eq(what, word("door"))) core_buf_put_str(into, word(ways[fold->way & LANDING_WAY_SHUT]));
    if (core_str_eq(what, word("owed"))) core_buf_put_u64(into, fold->owed.row_count);
    if (core_str_eq(what, word("open"))) core_buf_put_u64(into, fold->open[0].said.landing);
    return core_buf_len(into) != 0;
}

bool landing_fold_tell(const landing_fold *fold, core_str_t what, core_buf_t *into) {
    if (core_str_eq(what, word("line"))) return tell_line(fold, into);
    if (core_str_eq(what, word("waiting"))) return tell_waiting(fold, into);
    if (core_str_eq(what, word("cleared"))) return tell_cleared(fold, into);
    if (core_str_eq(what, word("order"))) return tell_order(fold, into);
    return tell_place(fold, what, into);
}
