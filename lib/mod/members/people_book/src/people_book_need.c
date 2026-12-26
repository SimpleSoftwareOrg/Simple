#include <stddef.h>

#include "lib/mod/members/people_book/src/people_book_glue.h"
#include "lib/mod/members/people_book/src/people_book_inner.h"

enum { SECOND_MICROS = 1000000 };

const clockwake_probe people_book_clock_probe = {
    .selector = "members.run", .wake_offset = offsetof(people_run, wake_s), .need = people_book_need_view};

static int64_t seconds_until(int64_t until_us, int64_t now_us) {
    if (now_us < 0) return CLOCKWAKE_DATA_MAX_S;
    if (until_us <= now_us) return 0;
    return (until_us - now_us - 1) / SECOND_MICROS + 1;
}

static clockwake_need need_of_ends(const people_open *open, int64_t time_us) {
    clockwake_need none = {.seconds = 0, .data_time = false};
    int64_t first_us = INT64_MAX;
    bool waits = people_yes_held(open->agreed) > 0u;
    if (!waits && open->invites->count == 0u) return none;
    if (time_us == INT64_MIN) return clockwake_data(0, false);
    if (waits) return clockwake_data(0, true);
    for (uint32_t index = 0; index < people_invites_held(open->invites); index++) {
        if (open->invites->rows[index].until_us < first_us) first_us = open->invites->rows[index].until_us;
    }
    return clockwake_data(seconds_until(first_us, time_us), true);
}

clockwake_need people_book_need(const people_open *open, int64_t time_us) {
    bool untold = people_news_conn(open->run) != 0u && !people_all_told(open->members, open->run);
    clockwake_need soon = {.seconds = untold ? 1u : 0u, .data_time = false};
    return clockwake_least(need_of_ends(open, time_us), soon);
}

clockwake_need people_book_need_view(const ev_view *view, int64_t time_us) {
    clockwake_need none = {.seconds = 0, .data_time = false};
    people_open open = {.agreed = people_book_read_agreed(view), .run = people_book_read_run(view)};
    people_lists lists;
    if (!people_read_lists(view, &lists) || open.agreed == NULL || open.run == NULL) return none;
    open.members = lists.members;
    open.invites = lists.invites;
    return people_book_need(&open, time_us);
}

void people_book_on_started(const ev_view *view, const ev_head *head, const ev_started *event, ev_out *out) {
    people_run run = {.starts = event->starts};
    people_open open = {.agreed = people_book_read_agreed(view), .run = &run};
    people_lists lists;
    if (!people_read_lists(view, &lists) || open.agreed == NULL) return;
    open.members = lists.members;
    open.invites = lists.invites;
    (void)clockwake_after_start(out, PEOPLE_BOOK_SLOT_WAKE, people_book_need(&open, head->time_us));
}
