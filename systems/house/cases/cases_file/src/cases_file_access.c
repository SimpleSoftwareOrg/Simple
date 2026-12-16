#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/house/cases/cases_file/cases_file_access.h"

static const house_profile_facts *profile_facts(const cases_file_viewer *viewer, const cases_file_profile *found) {
    cases_file_rights *room = viewer->room;
    const cases_people *people = viewer->people;
    uint32_t count = cases_file_bounded(people->link_count, CASES_FILE_LINKS);
    memset(room, 0, sizeof *room);
    room->profile.links = room->pointers;
    room->profile.erased = found->erased != 0u;
    for (uint32_t index = 0; index < count && room->profile.link_count < CASES_FILE_PROFILE_CASES; index++) {
        uint32_t held = room->profile.link_count;
        if (people->links[index].profile != found->profile) continue;
        cases_keep_facts(viewer->book, people->links[index].case_id, &room->facts[held]);
        room->pointers[held] = &room->facts[held];
        room->profile.link_count = held + 1u;
    }
    return &room->profile;
}

house_verdict cases_file_profile_verdict(const cases_file_viewer *viewer, const cases_file_profile *found, uint8_t action) {
    house_case_ask ask = {.action = action, .today = viewer->today};
    if (found != NULL) ask.profile = profile_facts(viewer, found);
    return house_access_case(viewer->caller, &ask);
}

bool cases_file_may_see_profile(const cases_file_viewer *viewer, const cases_file_profile *found) {
    return cases_file_profile_verdict(viewer, found, HOUSE_CASE_PERSON).answer == HOUSE_ALLOWED;
}

bool cases_file_may_see_case(const cases_file_viewer *viewer, uint32_t case_id) {
    house_case_facts facts = {0};
    house_case_ask ask = {.action = HOUSE_CASE_GET, .today = viewer->today, .target = &facts};
    if (cases_keep_find(viewer->book, case_id) == NULL) return false;
    cases_keep_facts(viewer->book, case_id, &facts);
    return house_access_case(viewer->caller, &ask).answer == HOUSE_ALLOWED;
}

uint32_t cases_file_profile_cases(const cases_file_viewer *viewer, uint32_t profile) {
    const cases_people *people = viewer->people;
    uint32_t count = cases_file_bounded(people->link_count, CASES_FILE_LINKS);
    uint32_t seen = 0;
    for (uint32_t index = 0; index < count; index++) {
        if (people->links[index].profile == profile && cases_file_may_see_case(viewer, people->links[index].case_id)) seen++;
    }
    return seen;
}
