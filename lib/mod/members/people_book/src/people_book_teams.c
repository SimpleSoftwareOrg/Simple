#include <string.h>

#include "lib/mod/members/people_book/src/people_book_glue.h"

static uint32_t rows_of(const people_teams *state, const people_team_joined *event, bool *here) {
    uint32_t found = 0;
    *here = false;
    for (uint32_t index = 0; index < people_team_rows_held(state); index++) {
        if (state->rows[index].person != event->person) continue;
        found++;
        if (state->rows[index].project == event->project) *here = true;
    }
    return found;
}

void people_book_teams_on_joined(people_teams *state, const ev_head *head, const people_team_joined *event) {
    bool here = false;
    uint32_t rows = rows_of(state, event, &here);
    if (here || event->act == 0u || rows >= PEOPLE_TEAMS_PER_PERSON || state->count >= PEOPLE_TEAM_ROWS_MOST) return;
    state->rows[state->count] = (people_team_row){
        .since_us = head->time_us, .act = event->act, .person = event->person, .project = event->project};
    state->count++;
}

void people_book_teams_on_left(people_teams *state, const ev_head *head, const people_team_left *event) {
    uint32_t count = people_team_rows_held(state);
    (void)head;
    for (uint32_t index = 0; index < count; index++) {
        people_team_row *row = &state->rows[index];
        if (row->person != event->person || row->project != event->project) continue;
        memmove(row, row + 1, (size_t)(count - 1u - index) * sizeof *row);
        memset(&state->rows[count - 1u], 0, sizeof *row);
        state->count = count - 1u;
        return;
    }
}
