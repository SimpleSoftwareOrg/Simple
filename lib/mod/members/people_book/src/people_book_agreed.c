#include <limits.h>
#include <string.h>

#include "lib/fmt/sha256/sha256.h"
#include "lib/mod/acts/catalog/acts_rules.h"
#include "lib/mod/members/people_book/src/people_book_glue.h"
#include "lib/mod/members/people_book/src/people_book_inner.h"

enum { PROJECT_PLACE = 32, PAIR_BYTES = 8, NUMBER_BYTES = 4 };

uint32_t people_yes_held(const people_agreed *agreed) {
    return agreed->count < ACTS_OPEN_MOST ? agreed->count : ACTS_OPEN_MOST;
}

static bool is_ours(const acts_accepted *event) {
    return event->asking_part == ACTS_PART_PEOPLE && (event->kind == ACTS_NEW_OWNER || event->kind == ACTS_INTO_TEAM);
}

const people_yes *people_yes_for(const people_agreed *agreed, uint64_t act, uint16_t kind) {
    for (uint32_t index = 0; index < people_yes_held(agreed); index++) {
        const acts_accepted *accepted = &agreed->rows[index].accepted;
        if (accepted->act == act && accepted->kind == kind) return &agreed->rows[index];
    }
    return NULL;
}

void people_book_agreed_on_accepted(people_agreed *state, const ev_head *head, const acts_accepted *event) {
    if (!is_ours(event) || state->count >= ACTS_OPEN_MOST || people_yes_for(state, event->act, event->kind) != NULL) return;
    state->rows[state->count] = (people_yes){.accepted = *event, .seq = head->seq};
    state->count++;
}

static void drop_at(people_agreed *state, uint32_t place) {
    people_yes *row = &state->rows[place];
    uint32_t last = people_yes_held(state) - 1u;
    memmove(row, row + 1, (size_t)(last - place) * sizeof *row);
    memset(&state->rows[last], 0, sizeof *row);
    state->count = last;
}

void people_book_agreed_on_ended(people_agreed *state, const ev_head *head, const acts_ended *event) {
    (void)head;
    for (uint32_t place = 0; place < people_yes_held(state); place++) {
        const acts_accepted *accepted = &state->rows[place].accepted;
        if (accepted->act != event->act || accepted->reference != event->reference || accepted->asking_part != event->asking_part) continue;
        drop_at(state, place);
        return;
    }
}

void people_book_agreed_on_removed(people_agreed *state, const ev_head *head, const people_person_removed *event) {
    uint32_t place = 0;
    (void)head;
    while (place < people_yes_held(state)) {
        if (state->rows[place].accepted.whose == event->person) {
            drop_at(state, place);
        } else {
            place++;
        }
    }
}

void people_book_agreed_on_tick(people_agreed *state, const ev_head *head, const clock_tick *event) {
    uint32_t place = 0;
    (void)event;
    while (ev_time_known(head) && place < people_yes_held(state)) {
        if (state->rows[place].accepted.until_us <= head->time_us) {
            drop_at(state, place);
        } else {
            place++;
        }
    }
}

static void put_number(unsigned char *place, uint32_t value) {
    for (uint32_t index = 0; index < NUMBER_BYTES; index++) place[index] = value >> (index * CHAR_BIT) & UINT8_MAX;
}

static uint32_t project_of(const acts_accepted *accepted) {
    return accepted->reference >> PROJECT_PLACE & UINT32_MAX;
}

static bool team_question(const acts_accepted *accepted, acts_asked *asked) {
    unsigned char pair[PAIR_BYTES];
    uint32_t project = project_of(accepted);
    put_number(pair, accepted->whose);
    put_number(pair + NUMBER_BYTES, project);
    asked->reference = (uint64_t)project << PROJECT_PLACE | accepted->whose;
    return sha256_of(pair, sizeof pair, asked->subject_digest);
}

static bool owner_question(const people_lists *lists, const acts_accepted *accepted, acts_asked *asked) {
    const people_person *row = people_person_of(lists->members, accepted->whose);
    if (row == NULL) return false;
    asked->reference = accepted->reference;
    memcpy(asked->subject_digest, row->address_digest, sizeof asked->subject_digest);
    return true;
}

static bool agreer_is_owner(const people_members *members, const acts_accepted *accepted) {
    const people_person *agreer = people_person_of(members, accepted->person);
    return agreer != NULL && agreer->owner != 0u;
}

static acts_use may_use(const people_lists *lists, const people_yes *yes, const ev_head *head) {
    acts_asked asked = {.whose = yes->accepted.whose, .kind = yes->accepted.kind, .asking_part = ACTS_PART_PEOPLE};
    acts_own_clock clock = {.accepted_seq = yes->seq, .tick_seq = head->seq, .tick_time_us = head->time_us};
    bool known = asked.kind == ACTS_INTO_TEAM ? team_question(&yes->accepted, &asked) : owner_question(lists, &yes->accepted, &asked);
    return known && agreer_is_owner(lists->members, &yes->accepted) ? acts_may_use(&asked, &yes->accepted, &clock) : ACTS_USE_OTHER_ACT;
}

static bool new_owner(const people_lists *lists, const acts_accepted *accepted, ev_out *out) {
    people_owner_accepted event = {.act = accepted->act, .person = accepted->whose, .how = PEOPLE_BY_TOUCH};
    if (people_may_own(lists, accepted->whose, PEOPLE_BY_TOUCH) != PEOPLE_ALLOWED) return false;
    return people_book_emit_owner_accepted(out, &event);
}

static bool into_team(const people_lists *lists, const acts_accepted *accepted, ev_out *out) {
    people_team_joined event = {.act = accepted->act, .person = accepted->whose, .project = project_of(accepted)};
    if (people_may_join(lists, event.person, event.project) != PEOPLE_ALLOWED) return false;
    return people_book_emit_team_joined(out, &event);
}

static bool still_waits(acts_use use) {
    return use == ACTS_USE_OLD_CLOCK || use == ACTS_USE_NO_TIME || use == ACTS_USE_TOO_EARLY || use == ACTS_USE_TOO_LATE;
}

bool people_do_one(const people_lists *lists, people_agreed *agreed, const ev_head *head, ev_out *out) {
    for (uint32_t index = 0; index < people_yes_held(agreed); index++) {
        const acts_accepted *accepted = &agreed->rows[index].accepted;
        acts_use use = may_use(lists, &agreed->rows[index], head);
        acts_ended ended;
        bool done = false;
        if (still_waits(use)) continue;
        if (use == ACTS_USE_NOW) done = accepted->kind == ACTS_NEW_OWNER ? new_owner(lists, accepted, out) : into_team(lists, accepted, out);
        ended = (acts_ended){.act = accepted->act, .reference = accepted->reference,
                             .how = done ? ACTS_DONE : ACTS_FAILED, .asking_part = accepted->asking_part};
        people_book_agreed_on_ended(agreed, head, &ended);
        return people_book_emit_act_ended(out, &ended);
    }
    return false;
}
