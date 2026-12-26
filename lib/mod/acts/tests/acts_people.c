#include <stddef.h>
#include <string.h>

#include "lib/mod/acts/tests/acts_people.h"

enum {
    PEOPLE_SLOT_ADDED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 0,
    PEOPLE_SLOT_ACCEPTED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 1,
    PEOPLE_SLOT_REMOVED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 2,
    PEOPLE_SLOT_JOINED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 3,
    PEOPLE_SLOT_LEFT = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 4
};

static void on_added(void *state, const ev_head *head, const unsigned char *payload) {
    people_members *members = state;
    people_person_added event;
    (void)head;
    memcpy(&event, payload, sizeof event);
    if (members->count >= PEOPLE_MOST) return;
    members->rows[members->count].person = event.person;
    members->count++;
}

static void on_accepted(void *state, const ev_head *head, const unsigned char *payload) {
    people_members *members = state;
    people_owner_accepted event;
    (void)head;
    memcpy(&event, payload, sizeof event);
    for (uint32_t index = 0; index < members->count; index++) {
        if (members->rows[index].person == event.person) members->rows[index].owner = 1;
    }
}

static void on_removed(void *state, const ev_head *head, const unsigned char *payload) {
    people_members *members = state;
    people_person_removed event;
    (void)head;
    memcpy(&event, payload, sizeof event);
    for (uint32_t index = 0; index < members->count; index++) {
        if (members->rows[index].person != event.person) continue;
        members->count--;
        members->rows[index] = members->rows[members->count];
        memset(&members->rows[members->count], 0, sizeof members->rows[0]);
        return;
    }
}

static void on_joined(void *state, const ev_head *head, const unsigned char *payload) {
    people_teams *teams = state;
    people_team_joined event;
    memcpy(&event, payload, sizeof event);
    if (teams->count >= PEOPLE_TEAM_ROWS_MOST) return;
    teams->rows[teams->count] = (people_team_row){
        .since_us = head->time_us, .act = event.act, .person = event.person, .project = event.project};
    teams->count++;
}

static void on_left(void *state, const ev_head *head, const unsigned char *payload) {
    people_teams *teams = state;
    people_team_left event;
    (void)head;
    memcpy(&event, payload, sizeof event);
    for (uint32_t index = 0; index < teams->count; index++) {
        if (teams->rows[index].person != event.person || teams->rows[index].project != event.project) continue;
        teams->count--;
        teams->rows[index] = teams->rows[teams->count];
        memset(&teams->rows[teams->count], 0, sizeof teams->rows[0]);
        return;
    }
}

static const ev_entry *const people_slots[] = {&people_person_added_entry, &people_owner_accepted_entry,
                                               &people_person_removed_entry, &people_team_joined_entry, &people_team_left_entry};

static const ev_fold members_folds[] = {
    {.kind = PEOPLE_SLOT_ADDED, .least = sizeof(people_person_added), .entry = &people_person_added_entry, .fold = on_added},
    {.kind = PEOPLE_SLOT_ACCEPTED, .least = sizeof(people_owner_accepted), .entry = &people_owner_accepted_entry, .fold = on_accepted},
    {.kind = PEOPLE_SLOT_REMOVED, .least = sizeof(people_person_removed), .entry = &people_person_removed_entry, .fold = on_removed},
};

static const ev_fold teams_folds[] = {
    {.kind = PEOPLE_SLOT_JOINED, .least = sizeof(people_team_joined), .entry = &people_team_joined_entry, .fold = on_joined},
    {.kind = PEOPLE_SLOT_LEFT, .least = sizeof(people_team_left), .entry = &people_team_left_entry, .fold = on_left},
};

static const ev_selector people_selectors[] = {
    {.name = "members.members", .offset = offsetof(acts_people_state, members), .bytes = sizeof(people_members),
     .folds = members_folds, .fold_count = sizeof members_folds / sizeof members_folds[0]},
    {.name = "members.teams", .offset = offsetof(acts_people_state, teams), .bytes = sizeof(people_teams),
     .folds = teams_folds, .fold_count = sizeof teams_folds / sizeof teams_folds[0]},
};

const ev_module acts_people_module = {
    .name = "members.pretend",
    .selectors = people_selectors,
    .selector_count = sizeof people_selectors / sizeof people_selectors[0],
    .slots = people_slots,
    .slot_count = sizeof people_slots / sizeof people_slots[0],
    .state_bytes = sizeof(acts_people_state),
};
