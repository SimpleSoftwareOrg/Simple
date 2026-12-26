#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/sha256/sha256.h"
#include "systems/access/work/access_ask/src/access_ask_glue.h"

static void put_u32_le(unsigned char *out, uint32_t value) {
    out[0] = value & UINT8_MAX;
    out[1] = (value >> 8) & UINT8_MAX;
    out[2] = (value >> 16) & UINT8_MAX;
    out[3] = (value >> 24) & UINT8_MAX;
}

const people_person *access_ask_person(const access_ask_facts *facts, uint32_t person) {
    uint32_t limit = facts->members->count < PEOPLE_MOST ? facts->members->count : PEOPLE_MOST;
    for (uint32_t index = 0; index < limit; index++) {
        if (facts->members->rows[index].person == person) return &facts->members->rows[index];
    }
    return NULL;
}

bool access_ask_in_team(const access_ask_facts *facts, uint32_t person, uint32_t project) {
    uint32_t limit = facts->teams->count < PEOPLE_TEAM_ROWS_MOST ? facts->teams->count : PEOPLE_TEAM_ROWS_MOST;
    for (uint32_t index = 0; index < limit; index++) {
        const people_team_row *row = &facts->teams->rows[index];
        if (row->person == person && row->project == project) return true;
    }
    return false;
}

static bool has_other_owner_with_passkey(const access_ask_facts *facts, uint32_t excluded) {
    uint32_t limit = facts->members->count < PEOPLE_MOST ? facts->members->count : PEOPLE_MOST;
    for (uint32_t index = 0; index < limit; index++) {
        const people_person *row = &facts->members->rows[index];
        if (row->person != excluded && row->owner != 0u && passkeys_count_of(facts->keys, row->person) > 0u) return true;
    }
    return false;
}

static bool on_owners_list(const people_owners *owners, const people_person *person) {
    uint32_t limit = owners->count < PEOPLE_OWNERS_MOST ? owners->count : PEOPLE_OWNERS_MOST;
    if (owners->digest_key != person->digest_key) return false;
    for (uint32_t index = 0; index < limit; index++) {
        if (memcmp(owners->rows[index].address_digest, person->address_digest, PEOPLE_DIGEST_BYTES) == 0) return true;
    }
    return false;
}

static uint32_t team_rows_of(const people_teams *teams, uint32_t person) {
    uint32_t limit = teams->count < PEOPLE_TEAM_ROWS_MOST ? teams->count : PEOPLE_TEAM_ROWS_MOST;
    uint32_t found = 0;
    for (uint32_t index = 0; index < limit; index++) {
        if (teams->rows[index].person == person) found++;
    }
    return found;
}

static const people_invite *find_invite(const people_invites *invites, uint32_t invite) {
    uint32_t limit = invites->count < PEOPLE_INVITES_MOST ? invites->count : PEOPLE_INVITES_MOST;
    for (uint32_t index = 0; index < limit; index++) {
        if (invites->rows[index].invite == invite) return &invites->rows[index];
    }
    return NULL;
}

uint8_t access_ask_do_invitation_withdraw(const access_ask_run *run) {
    const people_invite *invite = find_invite(run->facts.invites, run->wish.first);
    people_invite_ended ended = {
        .invite = run->wish.first,
        .by_person = run->asker.person,
        .how = PEOPLE_INVITE_WITHDRAWN,
        .why = PEOPLE_INVITE_BY_HAND,
    };
    if (invite == NULL) return ACCESS_NOT_THERE;
    if (ev_time_known(run->head) && run->head->time_us >= invite->until_us) return ACCESS_NOT_THERE;
    access_ask_answer(run, ACCESS_DONE, ACCESS_NOT_REFUSED, run->wish.number);
    (void)access_ask_emit_people_invite_ended(run->out, &ended);
    return ACCESS_NOT_REFUSED;
}

uint8_t access_ask_do_person_remove(const access_ask_run *run) {
    const people_person *person = access_ask_person(&run->facts, run->wish.first);
    people_person_removed removed = {
        .person = run->wish.first,
        .by_person = run->asker.person,
        .why = run->wish.first == run->asker.person ? PEOPLE_LEFT : PEOPLE_TAKEN_OUT,
    };
    if (person == NULL) return ACCESS_NOT_THERE;
    if (person->owner != 0u && !has_other_owner_with_passkey(&run->facts, person->person)) return ACCESS_LAST_OWNER;
    access_ask_answer(run, ACCESS_DONE, ACCESS_NOT_REFUSED, run->wish.number);
    (void)access_ask_emit_people_person_removed(run->out, &removed);
    return ACCESS_NOT_REFUSED;
}

uint8_t access_ask_do_owner_accept(const access_ask_run *run) {
    const people_person *person = access_ask_person(&run->facts, run->wish.first);
    acts_asked asked = {
        .reference = run->head->seq,
        .whose = run->wish.first,
        .kind = ACTS_NEW_OWNER,
        .asking_part = ACTS_PART_PEOPLE,
    };
    if (person == NULL) return ACCESS_NOT_THERE;
    if (person->owner != 0u) return ACCESS_OWNER_ALREADY;
    if (!on_owners_list(run->facts.owners, person)) return ACCESS_NOT_ON_LIST;
    memcpy(asked.subject_digest, person->address_digest, ACTS_DIGEST_BYTES);
    core_buf_truncate(run->reader->text, 0);
    core_buf_put_str(run->reader->text, core_str_from_cstr("Person "));
    core_buf_put_u64(run->reader->text, run->wish.first);
    core_buf_put_str(run->reader->text,
                     core_str_from_cstr(" becomes an owner and may then decide about people, keys, money and machines."));
    return access_ask_wait(run, &asked);
}

static bool team_digest(uint32_t person, uint32_t project, uint8_t digest[ACTS_DIGEST_BYTES]) {
    unsigned char pair[8];
    put_u32_le(pair, person);
    put_u32_le(pair + 4, project);
    return sha256_of(pair, sizeof pair, digest);
}

static void put_team_text(const access_ask_run *run) {
    core_buf_truncate(run->reader->text, 0);
    core_buf_put_str(run->reader->text, core_str_from_cstr("Person "));
    core_buf_put_u64(run->reader->text, run->wish.first);
    core_buf_put_str(run->reader->text, core_str_from_cstr(" joins the team of project "));
    core_buf_put_u64(run->reader->text, run->wish.second);
    core_buf_put_str(run->reader->text, core_str_from_cstr(" and may then send its versions to everybody."));
}

uint8_t access_ask_do_team_add(const access_ask_run *run) {
    const people_person *person = access_ask_person(&run->facts, run->wish.first);
    acts_asked asked = {
        .reference = (uint64_t)run->wish.first + ((uint64_t)run->wish.second << 32),
        .whose = run->wish.first,
        .kind = ACTS_INTO_TEAM,
        .asking_part = ACTS_PART_PEOPLE,
    };
    if (person == NULL) return ACCESS_NOT_THERE;
    if (person->owner != 0u || access_ask_in_team(&run->facts, person->person, run->wish.second)) return ACCESS_IN_TEAM;
    if (team_rows_of(run->facts.teams, person->person) >= PEOPLE_TEAMS_PER_PERSON ||
        run->facts.teams->count >= PEOPLE_TEAM_ROWS_MOST) return ACCESS_TEAM_FULL;
    if (!team_digest(person->person, run->wish.second, asked.subject_digest)) {
        access_ask_answer(run, ACCESS_BROKEN, ACCESS_NOT_REFUSED, 0);
        return ACCESS_NOT_REFUSED;
    }
    put_team_text(run);
    return access_ask_wait(run, &asked);
}

uint8_t access_ask_do_team_take_out(const access_ask_run *run) {
    people_team_left left = {
        .person = run->wish.first,
        .project = run->wish.second,
        .by_person = run->asker.person,
        .why = run->wish.first == run->asker.person ? PEOPLE_TEAM_WENT : PEOPLE_TEAM_TAKEN_OUT,
    };
    if (!access_ask_in_team(&run->facts, run->wish.first, run->wish.second)) return ACCESS_NOT_IN_TEAM;
    access_ask_answer(run, ACCESS_DONE, ACCESS_NOT_REFUSED, run->wish.number);
    (void)access_ask_emit_people_team_left(run->out, &left);
    return ACCESS_NOT_REFUSED;
}
