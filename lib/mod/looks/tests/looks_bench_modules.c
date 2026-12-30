#include <stddef.h>
#include <string.h>

#include "lib/mod/looks/catalog/looks_catalog.h"
#include "lib/mod/looks/tests/looks_bench_modules.h"

enum {
    BENCH_SLOT_ADDED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 0,
    BENCH_SLOT_ACCEPTED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 1,
    BENCH_SLOT_REMOVED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 2
};

enum { CROWD_SLOT_JOINED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 0, CROWD_SLOT_ASKED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 1 };

static people_person *row_with(people_members *members, uint32_t person) {
    for (uint32_t index = 0; index < PEOPLE_MOST; index++) {
        if (members->rows[index].person == person) return &members->rows[index];
    }
    return NULL;
}

static void bench_on_added(void *state, const ev_head *head, const unsigned char *payload) {
    people_members *members = state;
    people_person_added event;
    (void)head;
    memcpy(&event, payload, sizeof event);
    if (members->count >= PEOPLE_MOST || row_with(members, event.person) != NULL) return;
    members->rows[members->count].person = event.person;
    members->count++;
}

static void bench_on_accepted(void *state, const ev_head *head, const unsigned char *payload) {
    people_owner_accepted event;
    people_person *row = NULL;
    (void)head;
    memcpy(&event, payload, sizeof event);
    row = row_with(state, event.person);
    if (row != NULL) row->owner = 1;
}

static void bench_on_removed(void *state, const ev_head *head, const unsigned char *payload) {
    people_members *members = state;
    people_person_removed event;
    people_person *row = NULL;
    (void)head;
    memcpy(&event, payload, sizeof event);
    row = row_with(members, event.person);
    if (row == NULL) return;
    members->count--;
    *row = members->rows[members->count];
    memset(&members->rows[members->count], 0, sizeof *row);
}

static void crowd_on_joined(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    people_team_joined event;
    (void)view;
    (void)head;
    memcpy(&event, payload, sizeof event);
    for (uint32_t index = 0; index < event.project && index < LOOKS_BENCH_CROWD_MOST; index++) {
        looks_asked asked = {.tap = index, .event = LOOKS_BENCH_CROWD_EVENT, .person = event.person, .system = 2, .kind = 4100,
                             .why = LOOKS_FIND, .asker_class = LOOKS_ASKER_PERSON};
        unsigned char *place = ev_reserve(out, CROWD_SLOT_ASKED, sizeof asked);
        if (place == NULL) return;
        memcpy(place, &asked, sizeof asked);
        ev_commit(out);
    }
}

static const ev_entry *const people_slots[] = {&people_person_added_entry, &people_owner_accepted_entry, &people_person_removed_entry};

static const ev_fold members_folds[] = {
    {.kind = BENCH_SLOT_ADDED, .least = sizeof(people_person_added), .entry = &people_person_added_entry, .fold = bench_on_added},
    {.kind = BENCH_SLOT_ACCEPTED, .least = sizeof(people_owner_accepted), .entry = &people_owner_accepted_entry,
     .fold = bench_on_accepted},
    {.kind = BENCH_SLOT_REMOVED, .least = sizeof(people_person_removed), .entry = &people_person_removed_entry,
     .fold = bench_on_removed},
};

static const ev_selector people_selectors[] = {
    {.name = "members.members", .offset = 0, .bytes = sizeof(people_members), .folds = members_folds,
     .fold_count = sizeof members_folds / sizeof members_folds[0]},
};

const ev_module looks_bench_people = {
    .name = "members.pretend",
    .selectors = people_selectors,
    .selector_count = 1,
    .slots = people_slots,
    .slot_count = sizeof people_slots / sizeof people_slots[0],
    .state_bytes = sizeof(people_members),
};

static const ev_entry *const crowd_slots[] = {&people_team_joined_entry, &looks_asked_entry};

static const ev_emit crowd_emits[] = {{.kind = CROWD_SLOT_ASKED, .most = LOOKS_BENCH_CROWD_MOST, .entry = &looks_asked_entry}};

static const ev_handler crowd_handlers[] = {
    {.kind = CROWD_SLOT_JOINED, .least = sizeof(people_team_joined), .entry = &people_team_joined_entry, .handle = crowd_on_joined,
     .emits = crowd_emits, .emit_count = 1},
};

const ev_module looks_bench_crowd = {
    .name = "looks.crowd",
    .handlers = crowd_handlers,
    .handler_count = 1,
    .slots = crowd_slots,
    .slot_count = sizeof crowd_slots / sizeof crowd_slots[0],
};
