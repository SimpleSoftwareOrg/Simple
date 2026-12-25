#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/moveover/moveover.h"
#include "lib/ds/moveover/src/moveover_internal.h"

typedef moveover_rc (*fact_rule)(moveover *book, const moveover_fact *fact);

static bool is_quiet(const moveover_fact *fact) {
    return fact->compared != 0 && fact->differed == fact->explained;
}

static moveover_rc count_day(moveover *book, const moveover_fact *fact) {
    moveover_row *row = &book->rows[fact->part - 1u];
    if (fact->day == 0 || fact->day > MOVEOVER_DAY_MOST) return MOVEOVER_NO_SUCH_DAY;
    if (fact->differed > fact->compared || fact->explained > fact->differed) return MOVEOVER_NO_SUCH_COUNT;
    if (fact->day == row->newest_day) return MOVEOVER_DAY_TWICE;
    if (fact->day < row->newest_day) return MOVEOVER_DAY_PAST;
    if (fact->day != row->newest_day + 1u) row->quiet_days = 0;
    row->quiet_days = is_quiet(fact) ? row->quiet_days + 1u : 0;
    row->newest_day = fact->day;
    row->compared += fact->compared;
    return MOVEOVER_APPLIED;
}

static uint32_t next_number(const moveover *book) {
    uint32_t newest = 0;
    for (uint32_t index = 0; index < MOVEOVER_PARTS; index++) {
        if (book->rows[index].number > newest) newest = book->rows[index].number;
    }
    return newest + 1u;
}

static moveover_rc move(moveover *book, const moveover_fact *fact) {
    moveover_view view = moveover_look(book, fact->part, fact->day);
    moveover_row *row = &book->rows[fact->part - 1u];
    if (view.moved) return MOVEOVER_HAS_MOVED;
    if (view.waits_for != MOVEOVER_NO_PART) return MOVEOVER_PART_BEFORE;
    if (view.quiet_days < view.quiet_days_wanted) return MOVEOVER_TOO_FEW_DAYS;
    if (view.compared < view.compared_wanted) return MOVEOVER_TOO_FEW_CASES;
    row->number = next_number(book);
    row->who = MOVEOVER_NEW_WAY;
    return MOVEOVER_APPLIED;
}

static moveover_rc go_back(moveover *book, const moveover_fact *fact) {
    uint32_t number = next_number(book);
    if (book->rows[fact->part - 1u].who == MOVEOVER_OLD_WAY) return MOVEOVER_HAS_NOT_MOVED;
    for (uint32_t index = fact->part - 1u; index < MOVEOVER_PARTS; index++) {
        moveover_row *row = &book->rows[index];
        row->quiet_days = 0;
        if (row->who == MOVEOVER_OLD_WAY) continue;
        row->number = number;
        row->who = MOVEOVER_OLD_WAY;
    }
    return MOVEOVER_APPLIED;
}

static const fact_rule rules[] = {
    [MOVEOVER_DAY] = count_day,
    [MOVEOVER_MOVED] = move,
    [MOVEOVER_WENT_BACK] = go_back,
};

moveover_rc moveover_apply(moveover *book, const moveover_fact *fact) {
    uint32_t kind = (uint32_t)fact->kind;
    if (kind == MOVEOVER_NO_FACT || kind >= sizeof rules / sizeof rules[0]) return MOVEOVER_UNKNOWN_FACT;
    if (!moveover_is_part(fact->part)) return MOVEOVER_UNKNOWN_PART;
    return rules[kind](book, fact);
}
