#include <stddef.h>

#include "lib/mod/acts/catalog/acts_rules.h"
#include "lib/mod/passkeys/catalog/passkeys_rules.h"

static const people_person *member_of(const people_members *members, uint32_t person) {
    uint32_t count = members->count < PEOPLE_MOST ? members->count : PEOPLE_MOST;
    for (uint32_t index = 0; index < count; index++) {
        if (members->rows[index].person == person) return &members->rows[index];
    }
    return NULL;
}

static bool in_team(const people_teams *teams, uint32_t person, uint32_t project) {
    uint32_t count = teams->count < PEOPLE_TEAM_ROWS_MOST ? teams->count : PEOPLE_TEAM_ROWS_MOST;
    for (uint32_t index = 0; index < count; index++) {
        if (teams->rows[index].person == person && teams->rows[index].project == project) return true;
    }
    return false;
}

static bool is_theirs(const acts_rights *rights, const acts_open *act, const people_person *member) {
    if (act->kind == ACTS_NEW_PASSKEY) return act->whose == member->person;
    if (member->owner != 0u) return true;
    if (act->kind == ACTS_MONEY_LIMIT) return act->whose == member->person;
    return act->kind == ACTS_NEW_VERSION && in_team(rights->teams, member->person, act->whose);
}

acts_answer acts_may_agree(const acts_rights *rights, const acts_open *act, uint32_t person) {
    const people_person *member = person == 0u ? NULL : member_of(rights->members, person);
    passkeys_touch touch = act->kind == ACTS_NEW_PASSKEY ? PASSKEYS_TOUCH_ADDS : PASSKEYS_TOUCH_OTHER;
    passkeys_answer answer;
    if (member == NULL) return ACTS_NO_MEMBER;
    if (!is_theirs(rights, act, member)) return ACTS_NOT_THEIRS;
    answer = passkeys_may_touch(rights->keys, (passkeys_holder){.person = person, .owner = member->owner != 0u}, touch);
    if (answer == PASSKEYS_NEEDS_A_SECOND) return ACTS_NEEDS_A_SECOND;
    return answer == PASSKEYS_ALLOWED ? ACTS_COUNTS : ACTS_NOT_THEIR_PASSKEY;
}

acts_answer acts_yes_fits(const acts_waiting *waiting, const acts_agreed *event, int64_t now_us) {
    const acts_open *row = acts_of(waiting, event->act);
    if (row == NULL) return ACTS_NOT_OPEN;
    if (row->reference != event->reference || row->asking_part != event->asking_part) return ACTS_OTHER_QUESTION;
    if (row->person != 0u) return ACTS_HAS_ITS_YES;
    if (now_us == INT64_MIN) return ACTS_TIME_UNKNOWN;
    return now_us < row->until_us ? ACTS_COUNTS : ACTS_IS_OVER;
}

acts_answer acts_yes_allowed(const acts_rights *rights, const acts_open *act, const acts_agreed *event) {
    const passkeys_key *key = passkeys_key_of(rights->keys, event->key);
    if (key == NULL || key->person != event->person) return ACTS_NOT_THEIR_PASSKEY;
    return acts_may_agree(rights, act, event->person);
}
