#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/bytes.h"
#include "systems/access/work/access_view/src/access_view_glue.h"

uint32_t access_view_cut(uint32_t count, uint32_t limit) {
    return count < limit ? count : limit;
}

uint64_t access_view_team_ref(uint32_t person, uint32_t project) {
    return (uint64_t)person + ((uint64_t)project << CORE_BITS_OF_32);
}

const access_view_took *access_view_took_of(const access_view_taken *taken, uint64_t act, uint64_t reference) {
    uint32_t count = access_view_cut(taken->count, ACCESS_VIEW_TAKEN_MOST);
    for (uint32_t index = 0; index < count; index++) {
        if (taken->rows[index].act == act && taken->rows[index].reference == reference) return &taken->rows[index];
    }
    return NULL;
}

bool access_view_budget_ok(const rows *builder) {
    return rows_shown(builder) <= ACCESS_VIEW_TEXT_BUDGET - ACCESS_VIEW_MORE_BYTES;
}

sight_asker access_view_who(const access_view_world *world, const call_request *call) {
    sight_asker asker = {.person = call->ticket.person, .who = SIGHT_AGENT};
    uint32_t count = access_view_cut(world->members->count, PEOPLE_MOST);
    if (call->ticket.caller != CALL_CALLER_PERSON) return asker;
    asker.who = SIGHT_MEMBER;
    for (uint32_t index = 0; index < count; index++) {
        if (world->members->rows[index].person == call->ticket.person && world->members->rows[index].owner != 0u) {
            asker.who = SIGHT_OWNER;
            break;
        }
    }
    return asker;
}

bool access_view_sees(const sight_asker *asker, sight_kind kind, uint32_t whose) {
    sight_thing thing = {.whose = whose, .kind = kind};
    return sight_see(&sight_first, asker, &thing) == SIGHT_WHOLE;
}

static bool access_view_in_team(const people_teams *teams, uint32_t person, uint32_t project) {
    uint32_t count = access_view_cut(teams->count, PEOPLE_TEAM_ROWS_MOST);
    if (person == 0u) return false;
    for (uint32_t index = 0; index < count; index++) {
        if (teams->rows[index].person == person && teams->rows[index].project == project) return true;
    }
    return false;
}

bool access_view_sees_act(const access_view_subject *subject, const acts_open *act) {
    uint32_t whose = act->asker_class == ACTS_ASKER_PERSON ? act->asker : 0u;
    uint32_t shared = 0u;
    uint32_t shared_count = 0u;
    if (acts_over(act, subject->now_us)) return false;
    if (act->kind != ACTS_NEW_VERSION) {
        shared = act->whose;
        shared_count = 1u;
    } else if (access_view_in_team(subject->world.teams, subject->asker.person, act->whose)) {
        shared = subject->asker.person;
        shared_count = 1u;
    }
    sight_thing thing = {.shared_with = shared_count > 0u ? &shared : NULL, .shared_count = shared_count,
                         .whose = whose, .kind = SIGHT_WORK};
    return sight_see(&sight_first, &subject->asker, &thing) == SIGHT_WHOLE;
}

void access_view_pick_step(access_view_pick *best, uint64_t after, uint64_t value, uint32_t index) {
    if (value <= after) return;
    if (best->found && value >= best->key) return;
    best->found = true;
    best->key = value;
    best->index = index;
}
