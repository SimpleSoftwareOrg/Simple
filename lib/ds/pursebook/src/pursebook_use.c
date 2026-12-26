#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/ds/pursebook/pursebook.h"
#include "lib/ds/pursebook/src/pursebook_internal.h"

static pursebook_rc number_fits(const pursebook_run *run, uint64_t number) {
    uint64_t ahead = number - run->counted_to;
    if (number == 0) return PURSEBOOK_INCOMPLETE;
    if (run->told == TOLD_WHOLE_RUN || number <= run->counted_to) return PURSEBOOK_REPEATED;
    if (number == PURSEBOOK_WHOLE_RUN) return PURSEBOOK_APPLIED;
    if (ahead > PURSEBOOK_ANSWERS_AHEAD) return PURSEBOOK_ANSWERS_MISSING;
    return (run->counted_ahead >> (ahead - 1u) & 1u) != 0 ? PURSEBOOK_REPEATED : PURSEBOOK_APPLIED;
}

static void count_number(pursebook_run *run, uint64_t number) {
    run->counted_ahead |= UINT64_C(1) << (number - run->counted_to - 1u);
    for (; (run->counted_ahead & 1u) != 0; run->counted_ahead >>= 1u) run->counted_to++;
}

void pursebook_hold(pursebook *book, uint64_t purse, pursebook_share *share, uint64_t amount) {
    uint32_t slot = pursebook_slot(book, purse);
    if (slot == PURSEBOOK_NONE) return;
    if (book->purses[slot].used != UINT64_MAX) {
        book->purses[slot].used = pursebook_plus(book->purses[slot].used - share->now, amount);
    }
    share->now = amount;
}

static void count_in(pursebook *book, uint64_t purse, pursebook_share *share, const pursebook_answer *answer) {
    uint64_t counted = pursebook_plus(share->earlier, share->reserved);
    if (answer->number != PURSEBOOK_WHOLE_RUN) {
        pursebook_hold(book, purse, share, pursebook_plus(share->now, answer->amount));
        return;
    }
    pursebook_hold(book, purse, share, answer->amount > counted ? answer->amount - counted : 0);
    share->earlier = answer->amount - share->now;
}

static void keep_reserved(pursebook *book, uint64_t purse, pursebook_share *share) {
    pursebook_hold(book, purse, share, 0);
    share->reserved = share->earlier;
    share->earlier = 0;
}

static bool count(pursebook *book, pursebook_run *run, const pursebook_answer *answer) {
    uint64_t parent = pursebook_parent_of(book, run->purse);
    bool whole = answer->number == PURSEBOOK_WHOLE_RUN;
    uint64_t before;
    uint64_t spent;
    if (run->told == TOLD_NOTHING_AT_END) {
        keep_reserved(book, run->purse, &run->own);
        keep_reserved(book, parent, &run->above);
    }
    before = pursebook_plus(run->own.earlier, run->own.now);
    count_in(book, run->purse, &run->own, answer);
    count_in(book, parent, &run->above, answer);
    run->told = whole ? TOLD_WHOLE_RUN : TOLD_ANSWERS;
    if (!whole) count_number(run, answer->number);
    spent = pursebook_plus(run->own.earlier, run->own.now);
    return spent > before && spent > run->most;
}

pursebook_rc pursebook_use(pursebook *book, const pursebook_answer *answer) {
    pursebook_run *run = pursebook_run_of(book, answer->run);
    pursebook_rc fits = run == NULL ? PURSEBOOK_NO_SUCH_RUN : number_fits(run, answer->number);
    bool open;
    bool above;
    if (fits != PURSEBOOK_APPLIED) return fits;
    pursebook_turn(book, answer->time_s);
    open = pursebook_is_open(book, run->purse);
    above = count(book, run, answer);
    if (above) book->purses[pursebook_slot(book, run->purse)].overrun = 1;
    return above || (open && !pursebook_is_open(book, run->purse)) ? PURSEBOOK_APPLIED_AND_CLOSED : PURSEBOOK_APPLIED;
}
