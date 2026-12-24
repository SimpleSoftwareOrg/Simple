#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/ds/pursebook/pursebook.h"
#include "lib/ds/pursebook/src/pursebook_internal.h"

pursebook_run *pursebook_run_of(pursebook *book, uint64_t run) {
    for (uint32_t row = 0; row < PURSEBOOK_RUN_ROWS; row++) {
        if (run != 0 && book->runs[row].run == run) return &book->runs[row];
    }
    return NULL;
}

static uint32_t live_runs(const pursebook *book) {
    uint32_t live = 0;
    for (uint32_t row = 0; row < PURSEBOOK_RUN_ROWS; row++) live += pursebook_is_live(&book->runs[row]) ? 1u : 0u;
    return live;
}

static pursebook_run *place_for_run(pursebook *book) {
    pursebook_run *place = NULL;
    for (uint32_t row = 0; row < PURSEBOOK_RUN_ROWS; row++) {
        pursebook_run *run = &book->runs[row];
        if (pursebook_is_live(run)) continue;
        if (place == NULL || run->ended < place->ended) place = run;
    }
    return place;
}

static pursebook_rc room_for(const pursebook *book, const pursebook_wish *wish) {
    pursebook_view view = pursebook_look(book, wish->purse, wish->time_s);
    if (view.state == PURSEBOOK_UNKNOWN) return PURSEBOOK_NO_SUCH_PURSE;
    if (view.state != PURSEBOOK_OPEN && view.state != PURSEBOOK_PARENT_CLOSED) return PURSEBOOK_CLOSED;
    if (wish->most > view.own_room) return PURSEBOOK_NO_ROOM;
    return wish->most > view.room ? PURSEBOOK_PARENT_STOPS : PURSEBOOK_APPLIED;
}

pursebook_rc pursebook_reserve(pursebook *book, const pursebook_wish *wish) {
    pursebook_rc room = room_for(book, wish);
    if (wish->run == 0 || wish->most == 0) return PURSEBOOK_INCOMPLETE;
    if (pursebook_run_of(book, wish->run) != NULL) return PURSEBOOK_RUN_KNOWN;
    if (room != PURSEBOOK_APPLIED) return room;
    if (live_runs(book) == PURSEBOOK_LIVE_MOST) return PURSEBOOK_RUNS_FULL;
    pursebook_turn(book, wish->time_s);
    *place_for_run(book) = (pursebook_run){.run = wish->run, .purse = wish->purse, .most = wish->most};
    return PURSEBOOK_APPLIED;
}

static void count_as_reserved(pursebook *book, pursebook_run *run) {
    pursebook_hold(book, run->purse, &run->own, run->most);
    pursebook_hold(book, pursebook_parent_of(book, run->purse), &run->above, run->most);
    run->told = TOLD_NOTHING_AT_END;
}

pursebook_rc pursebook_release(pursebook *book, const pursebook_end *end) {
    pursebook_run *run = pursebook_run_of(book, end->run);
    if (run == NULL) return PURSEBOOK_NO_SUCH_RUN;
    if (run->ended != 0) return PURSEBOOK_RUN_ENDED;
    pursebook_turn(book, end->time_s);
    if (end->had_job && run->told == TOLD_NOTHING) count_as_reserved(book, run);
    book->ends++;
    run->ended = book->ends;
    return PURSEBOOK_APPLIED;
}
