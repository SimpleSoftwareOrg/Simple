#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/ds/pursebook/pursebook.h"
#include "lib/ds/pursebook/src/pursebook_internal.h"

static pursebook_run *run_of(pursebook *book, uint64_t run) {
    for (uint32_t row = 0; row < PURSEBOOK_RUN_ROWS; row++) {
        if (run != 0 && book->runs[row].run == run) return &book->runs[row];
    }
    return NULL;
}

static bool is_live(const pursebook_run *run) {
    return run->run != 0 && run->ended == 0;
}

static uint32_t live_runs(const pursebook *book) {
    uint32_t live = 0;
    for (uint32_t row = 0; row < PURSEBOOK_RUN_ROWS; row++) live += is_live(&book->runs[row]) ? 1u : 0u;
    return live;
}

static pursebook_run *place_for_run(pursebook *book) {
    pursebook_run *place = NULL;
    for (uint32_t row = 0; row < PURSEBOOK_RUN_ROWS; row++) {
        pursebook_run *run = &book->runs[row];
        if (is_live(run)) continue;
        if (place == NULL || run->ended < place->ended) place = run;
    }
    return place;
}

static pursebook_rc room_for(const pursebook *book, const pursebook_wish *wish) {
    pursebook_view view = pursebook_look(book, wish->purse, wish->time_s);
    if (view.state == PURSEBOOK_UNKNOWN) return PURSEBOOK_NO_SUCH_PURSE;
    if (view.state != PURSEBOOK_OPEN) return PURSEBOOK_CLOSED;
    if (wish->most > view.own_room) return PURSEBOOK_NO_ROOM;
    return wish->most > view.room ? PURSEBOOK_PARENT_STOPS : PURSEBOOK_APPLIED;
}

static void reserve_in(pursebook *book, uint64_t purse, uint64_t amount) {
    uint32_t slot = pursebook_slot(book, purse);
    if (slot != PURSEBOOK_NONE) book->purses[slot].reserved += amount;
}

static uint64_t parent_of(const pursebook *book, uint64_t purse) {
    return book->purses[pursebook_slot(book, purse)].parent;
}

pursebook_rc pursebook_reserve(pursebook *book, const pursebook_wish *wish) {
    pursebook_rc room = room_for(book, wish);
    if (wish->run == 0 || wish->most == 0) return PURSEBOOK_INCOMPLETE;
    if (run_of(book, wish->run) != NULL) return PURSEBOOK_RUN_KNOWN;
    if (room != PURSEBOOK_APPLIED) return room;
    if (live_runs(book) == PURSEBOOK_LIVE_MOST) return PURSEBOOK_RUNS_FULL;
    pursebook_turn(book, wish->time_s);
    reserve_in(book, wish->purse, wish->most);
    reserve_in(book, parent_of(book, wish->purse), wish->most);
    *place_for_run(book) = (pursebook_run){.run = wish->run, .purse = wish->purse, .left = wish->most};
    return PURSEBOOK_APPLIED;
}

static pursebook_rc number_fits(const pursebook_run *run, uint64_t number) {
    uint64_t ahead = number - run->counted_to;
    if (number == 0) return PURSEBOOK_INCOMPLETE;
    if (number <= run->counted_to) return PURSEBOOK_REPEATED;
    if (ahead > PURSEBOOK_ANSWERS_AHEAD) return PURSEBOOK_ANSWERS_MISSING;
    return (run->counted_ahead >> (ahead - 1u) & 1u) != 0 ? PURSEBOOK_REPEATED : PURSEBOOK_APPLIED;
}

static void count_number(pursebook_run *run, uint64_t number) {
    run->counted_ahead |= UINT64_C(1) << (number - run->counted_to - 1u);
    for (; (run->counted_ahead & 1u) != 0; run->counted_ahead >>= 1u) run->counted_to++;
}

static void take_from(pursebook *book, uint64_t purse, uint64_t reserved, uint64_t amount) {
    uint32_t slot = pursebook_slot(book, purse);
    if (slot == PURSEBOOK_NONE) return;
    book->purses[slot].reserved -= reserved;
    book->purses[slot].used = amount > UINT64_MAX - book->purses[slot].used ? UINT64_MAX : book->purses[slot].used + amount;
}

pursebook_rc pursebook_use(pursebook *book, const pursebook_answer *answer) {
    pursebook_run *run = run_of(book, answer->run);
    pursebook_rc fits = run == NULL ? PURSEBOOK_NO_SUCH_RUN : number_fits(run, answer->number);
    uint64_t reserved;
    if (fits != PURSEBOOK_APPLIED) return fits;
    pursebook_turn(book, answer->time_s);
    count_number(run, answer->number);
    reserved = answer->amount < run->left ? answer->amount : run->left;
    run->left -= reserved;
    take_from(book, run->purse, reserved, answer->amount);
    take_from(book, parent_of(book, run->purse), reserved, answer->amount);
    if (answer->amount == reserved) return PURSEBOOK_APPLIED;
    book->purses[pursebook_slot(book, run->purse)].overrun = 1;
    return PURSEBOOK_APPLIED_AND_CLOSED;
}

pursebook_rc pursebook_release(pursebook *book, uint64_t run) {
    pursebook_run *row = run_of(book, run);
    if (row == NULL) return PURSEBOOK_NO_SUCH_RUN;
    if (row->ended != 0) return PURSEBOOK_RUN_ENDED;
    take_from(book, row->purse, row->left, 0);
    take_from(book, parent_of(book, row->purse), row->left, 0);
    row->left = 0;
    book->ends++;
    row->ended = book->ends;
    return PURSEBOOK_APPLIED;
}
