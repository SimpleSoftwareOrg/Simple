#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/mod/members/people_book/tests/people_book_bench.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { JOURNAL_REOPEN = 4194304, ADDRESSES = 24, STEPS_MOST = 24, REFOLD_EVERY = 64, KINDS = 14, FILL_MOST = 48 };

typedef struct reader {
    const uint8_t *data;
    size_t size;
    size_t position;
} reader;

static people_book_state before;
static people_book_state after;
static bool opened;
static uint64_t starts;
static uint32_t runs;
static people_invite_sealed change;

static void require(bool holds) {
    if (!holds) abort();
}

static uint32_t take(reader *input, unsigned bytes) {
    uint32_t value = 0;
    for (unsigned index = 0; index < bytes && input->position < input->size; index++) {
        value = value << 8 | input->data[input->position++];
    }
    return value;
}

static uint32_t address_near(reader *input) {
    return take(input, 1) % ADDRESSES + 1u;
}

static uint16_t key_near(reader *input) {
    uint32_t pick = take(input, 1);
    uint32_t key = pick < 200u ? before.owners.digest_key : PEOPLE_BENCH_KEY + pick % 3u;
    return key == 0u ? PEOPLE_BENCH_KEY : key & UINT16_MAX;
}

static uint32_t person_near(reader *input) {
    uint32_t pick = take(input, 1);
    return pick < 240u && before.members.count > 0u ? before.members.rows[pick % before.members.count].person : pick + 1u;
}

static uint32_t invite_near(reader *input) {
    uint32_t pick = take(input, 1);
    return pick < 240u && before.invites.count > 0u ? before.invites.rows[pick % before.invites.count].invite : pick + 1u;
}

static uint32_t next_number(reader *input, uint32_t last) {
    uint32_t pick = take(input, 1);
    return pick < 230u || last < 8u ? last + 1u : last - pick % 8u;
}

static void move_time(reader *input) {
    uint32_t pick = take(input, 1);
    int64_t now_us = people_book_bench_now() == INT64_MIN ? people_bench_t0 : people_book_bench_now();
    if (pick < 64u) now_us += (int64_t)take(input, 2) * 60 * PEOPLE_BENCH_SECOND;
    people_book_bench_at(pick == 255u ? INT64_MIN : now_us);
}

static bool was_agreed(uint16_t kind, uint32_t person, uint32_t project) {
    for (uint32_t index = 0; index < before.agreed.count; index++) {
        const acts_accepted *yes = &before.agreed.rows[index].accepted;
        const people_person *agreer = people_person_of(&before.members, yes->person);
        if (yes->kind != kind || yes->whose != person || agreer == NULL || agreer->owner == 0u) continue;
        if (kind == ACTS_NEW_OWNER || yes->reference >> 32 == project) return true;
    }
    return false;
}

static void check_new_owner(const people_person *row) {
    const people_person *old = people_person_of(&before.members, row->person);
    if (row->owner == 0u || (old != NULL && old->owner != 0u)) return;
    require(old != NULL && people_on_the_list(&after.owners, (people_address){row->address_digest, row->digest_key}));
    require(people_owner_count(&before.members) == 0u || was_agreed(ACTS_NEW_OWNER, row->person, 0));
}

static void check_new_person(const people_person *row) {
    people_address address = {row->address_digest, row->digest_key};
    const people_invite *invite = people_invite_at(&before.invites, address);
    if (people_person_of(&before.members, row->person) != NULL) return;
    if (people_owner_count(&before.members) == 0u && people_on_the_list(&before.owners, address)) return;
    require(invite != NULL && people_invite_good(invite, people_book_bench_now()));
    require(people_invite_of(&after.invites, invite->invite) == NULL);
}

static void check_people(void) {
    require(after.members.count <= PEOPLE_MOST);
    for (uint32_t index = 0; index < after.members.count; index++) {
        const people_person *row = &after.members.rows[index];
        require(row->person != 0u && row->person <= after.members.last && (index == 0u || row[-1].person < row->person));
        require(people_person_at(&after.members, (people_address){row->address_digest, row->digest_key}) == row);
        check_new_owner(row);
        check_new_person(row);
    }
}

static void check_teams(void) {
    require(after.teams.count <= PEOPLE_TEAM_ROWS_MOST);
    for (uint32_t index = 0; index < after.teams.count; index++) {
        const people_team_row *row = &after.teams.rows[index];
        require(people_person_of(&after.members, row->person) != NULL);
        require(people_team_row_of(&after.teams, row->person, row->project) == row);
        if (people_team_row_of(&before.teams, row->person, row->project) != NULL) continue;
        require(was_agreed(ACTS_INTO_TEAM, row->person, row->project));
    }
}

static void check_change(const people_invite *old, const people_invite *row) {
    const people_person *changer = people_person_of(&before.members, change.by_person);
    if (memcmp(old, row, sizeof *row) == 0) return;
    require(change.invite == row->invite);
    if (change.why == PEOPLE_NEW_TEXT) {
        require(changer != NULL && changer->owner != 0u);
    } else {
        require(row->digest_key > old->digest_key || memcmp(row->address_digest, old->address_digest, PEOPLE_DIGEST_BYTES) == 0);
    }
}

static void check_invites(void) {
    int64_t now_us = people_book_bench_now();
    require(after.invites.count <= PEOPLE_INVITES_MOST);
    for (uint32_t index = 0; index < after.invites.count; index++) {
        const people_invite *row = &after.invites.rows[index];
        const people_person *inviter = people_person_of(&after.members, row->by_person);
        const people_invite *old = people_invite_of(&before.invites, row->invite);
        require(inviter != NULL && (index == 0u || row[-1].invite < row->invite));
        require(people_invite_at(&after.invites, (people_address){row->address_digest, row->digest_key}) == row);
        if (old != NULL) {
            check_change(old, row);
            continue;
        }
        require(inviter->owner != 0u && now_us != INT64_MIN && row->until_us > now_us && row->until_us <= now_us + people_bench_week_us);
    }
}

static void settle(bool list_changed) {
    people_book_bench_copy(&after);
    require(!evtest_kit_spoiled(people_book_bench_kit()));
    check_people();
    check_teams();
    check_invites();
    require(list_changed || people_owner_count(&before.members) == 0u || people_owner_count(&after.members) > 0u);
    before = after;
}

static void step_owners(reader *input) {
    uint32_t addresses[PEOPLE_OWNERS_MOST];
    uint32_t count = take(input, 1) % (PEOPLE_OWNERS_MOST + 1u);
    for (uint32_t index = 0; index < count; index++) addresses[index] = address_near(input);
    require(people_book_bench_owners(addresses, count, key_near(input)));
}

static void step_added(reader *input) {
    const people_invites *invites = &before.invites;
    uint32_t pick = take(input, 1);
    people_person_added event = people_book_bench_adding(next_number(input, before.members.last), address_near(input), 0);
    people_bench_text text = people_book_bench_text(event.person);
    event.digest_key = key_near(input);
    if (pick < 200u && invites->count > 0u) {
        const people_invite *invite = &invites->rows[pick % invites->count];
        event.invite = invite->invite;
        event.digest_key = invite->digest_key;
        if (pick % 8u != 0u) memcpy(event.address_digest, invite->address_digest, PEOPLE_DIGEST_BYTES);
    }
    require(people_book_bench_add_with(&event, &text));
}

static void step_invite(reader *input) {
    people_invite_made event = people_book_bench_inviting(next_number(input, before.invites.last), address_near(input));
    people_bench_text text = people_book_bench_text(event.invite);
    event.by_person = person_near(input);
    event.digest_key = key_near(input);
    if (take(input, 1) % 4u == 0u && people_book_bench_now() > 0) event.until_us = people_book_bench_now() + (int64_t)take(input, 3) * 1000000;
    require(people_book_bench_invite_with(&event, &text));
}

static void step_sealed(reader *input, bool of_invite) {
    uint32_t address = address_near(input);
    uint16_t key = key_near(input);
    people_bench_text text = people_book_bench_text(address);
    people_person_sealed person = people_book_bench_sealing(person_near(input), address, key);
    people_invite_sealed invite = people_book_bench_sealing_invite(invite_near(input), address, key);
    person.why = (take(input, 1) % 3u + 1u) & UINT8_MAX;
    person.by_person = take(input, 1) % 2u == 0u ? person.person : person_near(input);
    invite.why = person.why;
    invite.by_person = person.by_person;
    if (of_invite) change = invite;
    require(of_invite ? people_book_bench_seal_invite_with(&invite, &text) : people_book_bench_seal_with(&person, &text));
}

static void step_yes(reader *input) {
    people_bench_wish wish = {.kind = take(input, 1) % 2u == 0u ? ACTS_NEW_OWNER : ACTS_INTO_TEAM, .whose = person_near(input),
                              .project = take(input, 1) % 40u, .agreer = person_near(input)};
    acts_accepted event = people_book_bench_yes(&wish);
    uint32_t pick = take(input, 1);
    if (pick % 16u == 0u) event.subject_digest[pick / 16u] ^= 1u;
    if (pick % 16u == 1u) event.reference++;
    if (event.until_us < 1) event.until_us = 1;
    require(people_book_bench_accept(&event));
}

static void step_forged(reader *input, bool team) {
    people_owner_accepted owner = {.act = take(input, 1) % 2u, .person = person_near(input), .how = (take(input, 1) % 2u + 1u) & UINT8_MAX};
    people_team_joined joined = {.act = take(input, 1) + 1u, .person = owner.person, .project = take(input, 1) % 40u + 1u};
    if (before.agreed.count > 0u && take(input, 1) % 2u == 0u) joined.act = before.agreed.rows[0].accepted.act;
    require(team ? people_book_bench_step(PEOPLE_BENCH_TEAM_JOINED, &joined, sizeof joined)
                 : people_book_bench_step(PEOPLE_BENCH_OWNER_ACCEPTED, &owner, sizeof owner));
}

static void step_ends(reader *input, uint32_t pick) {
    people_team_left left = {.person = person_near(input), .project = take(input, 1) % 40u + 1u, .by_person = 1, .why = PEOPLE_TEAM_WENT};
    people_invite_ended ended = {.invite = take(input, 1) + 1u, .by_person = 1, .how = PEOPLE_INVITE_WITHDRAWN, .why = PEOPLE_INVITE_BY_HAND};
    if (pick == 0u) require(people_book_bench_step(PEOPLE_BENCH_TEAM_LEFT, &left, sizeof left));
    if (pick == 1u) require(people_book_bench_step(PEOPLE_BENCH_INVITE_ENDED, &ended, sizeof ended));
    if (pick == 2u) {
        uint32_t by_person = person_near(input);
        uint32_t why = take(input, 1) % 3u + 1u;
        require(people_book_bench_remove(left.person, by_person, why & UINT8_MAX));
    }
}

static uint32_t any_owner(void) {
    for (uint32_t index = 0; index < before.members.count; index++) {
        if (before.members.rows[index].owner != 0u) return before.members.rows[index].person;
    }
    return 0;
}

static void step_fill(reader *input) {
    uint32_t count = take(input, 1) % FILL_MOST;
    uint32_t base = take(input, 1) * 64u + 1000u;
    uint32_t owner = any_owner();
    for (uint32_t index = 0; owner != 0u && index < count; index++) {
        people_invite_made event = people_book_bench_inviting(before.invites.last + 1u, base + index);
        people_bench_text text = people_book_bench_text(base + index);
        event.by_person = owner;
        require(people_book_bench_invite_with(&event, &text));
        settle(false);
        if (index % 4u == 0u) continue;
        require(people_book_bench_add(before.members.last + 1u, base + index, event.invite));
        settle(false);
    }
}

static void step_known(reader *input, uint32_t pick) {
    if (pick == 9u) step_ends(input, take(input, 1) % 3u);
    if (pick == 10u) require(people_book_bench_tick());
    if (pick == 11u) require(people_book_bench_ask(address_near(input), key_near(input)));
    if (pick == 12u) step_fill(input);
    if (pick == 13u && take(input, 1) % 4u == 0u) require(people_book_bench_start(++starts));
}

static void one_step(reader *input) {
    uint32_t pick = take(input, 1) % KINDS;
    change = (people_invite_sealed){.invite = 0};
    if (pick == 0u) step_owners(input);
    if (pick == 1u || pick == 2u) step_added(input);
    if (pick == 3u) step_invite(input);
    if (pick == 4u || pick == 5u) step_sealed(input, pick == 5u);
    if (pick == 6u) step_yes(input);
    if (pick == 7u || pick == 8u) step_forged(input, pick == 8u);
    step_known(input, pick);
    settle(pick == 0u);
}

static bool open_again(void) {
    starts = 1;
    if (!people_book_bench_open_with_anna()) return false;
    people_book_bench_copy(&before);
    return true;
}

static void check_refold(void) {
    require(evtest_kit_refold(people_book_bench_kit()) == EVTEST_OK);
    people_book_bench_copy(&after);
    require(memcmp(&before, &after, sizeof before) == 0);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    reader input = {.data = data, .size = size};
    if (!opened || people_book_bench_kit()->journal_used > JOURNAL_REOPEN || before.members.last > INT32_MAX) {
        require(open_again());
        opened = true;
    }
    for (unsigned index = 0; index < STEPS_MOST && input.position < input.size; index++) {
        move_time(&input);
        one_step(&input);
    }
    if (++runs % REFOLD_EVERY == 0u) check_refold();
    return 0;
}
