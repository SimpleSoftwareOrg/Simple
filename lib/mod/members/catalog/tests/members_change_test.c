#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/members/catalog/members_catalog.h"
#include "lib/rt/evcat/evcat.h"

enum { LINES_MOST = 32, PAYLOAD_MOST = 558, TEXT_BYTES = 2, OLD_NUMBER = 1, NEW_NUMBER = 2, CHANGED_LINES = 4 };

enum { OWNER = 1, GUEST = 2, GONE = 3, OPEN_INVITE = 1, ENDED_INVITE = 2 };

typedef struct change_line {
    const ev_entry *entry;
    uint32_t bytes;
    _Alignas(8) unsigned char payload[PAYLOAD_MOST];
} change_line;

typedef struct change_state {
    people_owners owners;
    people_members members;
    people_invites invites;
} change_state;

static change_line lines[LINES_MOST];
static size_t line_count;
static size_t line_limit;
static change_state live;
static change_state whole;

static void digest_of(char address, uint16_t number, uint8_t *digest) {
    memset(digest, address + number, PEOPLE_DIGEST_BYTES);
}

static bool same_address(uint16_t number, const uint8_t *digest, uint16_t other_number, const uint8_t *other) {
    return number == other_number && memcmp(digest, other, PEOPLE_DIGEST_BYTES) == 0;
}

static people_person *person_row(uint32_t person) {
    for (uint32_t index = 0; index < live.members.count; index++) {
        if (live.members.rows[index].person == person) return &live.members.rows[index];
    }
    return NULL;
}

static people_invite *invite_row(uint32_t invite) {
    for (uint32_t index = 0; index < live.invites.count; index++) {
        if (live.invites.rows[index].invite == invite) return &live.invites.rows[index];
    }
    return NULL;
}

static bool on_the_list(const people_person *row) {
    for (uint32_t index = 0; index < live.owners.count; index++) {
        const uint8_t *digest = live.owners.rows[index].address_digest;
        if (same_address(live.owners.digest_key, digest, row->digest_key, row->address_digest)) return true;
    }
    return false;
}

static void fold_owners_set(const change_line *line) {
    const people_owners_set *set = (const void *)line->payload;
    memset(&live.owners, 0, sizeof live.owners);
    live.owners.count = set->count;
    live.owners.digest_key = set->digest_key;
    memcpy(live.owners.rows, line->payload + sizeof *set, set->count * sizeof live.owners.rows[0]);
    for (uint32_t index = 0; index < live.members.count; index++) {
        people_person *row = &live.members.rows[index];
        if (row->digest_key == set->digest_key && !on_the_list(row)) row->owner = 0;
    }
}

static void fold_owner_accepted(const change_line *line) {
    const people_owner_accepted *accepted = (const void *)line->payload;
    person_row(accepted->person)->owner = 1;
}

static void fold_person_added(const change_line *line) {
    const people_person_added *added = (const void *)line->payload;
    people_person *row = &live.members.rows[live.members.count++];
    *row = (people_person){.person = added->person, .address_bytes = added->address_bytes, .digest_key = added->digest_key,
        .held = added->held, .seal_version = added->seal_version};
    memcpy(row->address_digest, added->address_digest, PEOPLE_DIGEST_BYTES);
    memcpy(row->address, line->payload + sizeof *added, added->address_bytes);
}

static void fold_person_removed(const change_line *line) {
    const people_person_removed *removed = (const void *)line->payload;
    people_person *row = person_row(removed->person);
    people_person *last = &live.members.rows[--live.members.count];
    if (row != last) *row = *last;
    memset(last, 0, sizeof *last);
}

static void fold_invite_made(const change_line *line) {
    const people_invite_made *made = (const void *)line->payload;
    people_invite *row = &live.invites.rows[live.invites.count++];
    *row = (people_invite){.until_us = made->until_us, .invite = made->invite, .by_person = made->by_person,
        .address_bytes = made->address_bytes, .digest_key = made->digest_key, .held = made->held,
        .seal_version = made->seal_version};
    memcpy(row->code_digest, made->code_digest, PEOPLE_DIGEST_BYTES);
    memcpy(row->address_digest, made->address_digest, PEOPLE_DIGEST_BYTES);
    memcpy(row->address, line->payload + sizeof *made, made->address_bytes);
}

static void fold_invite_ended(const change_line *line) {
    const people_invite_ended *ended = (const void *)line->payload;
    people_invite *row = invite_row(ended->invite);
    people_invite *last = &live.invites.rows[--live.invites.count];
    if (row != last) *row = *last;
    memset(last, 0, sizeof *last);
}

static void fold_person_sealed(const change_line *line) {
    const people_person_sealed *sealed = (const void *)line->payload;
    people_person *row = person_row(sealed->person);
    if (row == NULL) return;
    row->address_bytes = sealed->address_bytes;
    row->digest_key = sealed->digest_key;
    row->held = sealed->held;
    row->seal_version = sealed->seal_version;
    memcpy(row->address_digest, sealed->address_digest, PEOPLE_DIGEST_BYTES);
    memset(row->address, 0, sizeof row->address);
    memcpy(row->address, line->payload + sizeof *sealed, sealed->address_bytes);
}

static void fold_invite_sealed(const change_line *line) {
    const people_invite_sealed *sealed = (const void *)line->payload;
    people_invite *row = invite_row(sealed->invite);
    if (row == NULL) return;
    row->address_bytes = sealed->address_bytes;
    row->digest_key = sealed->digest_key;
    row->held = sealed->held;
    row->seal_version = sealed->seal_version;
    memcpy(row->address_digest, sealed->address_digest, PEOPLE_DIGEST_BYTES);
    memset(row->address, 0, sizeof row->address);
    memcpy(row->address, line->payload + sizeof *sealed, sealed->address_bytes);
}

static void fold(const change_line *line) {
    if (line->entry == &people_owners_set_entry) fold_owners_set(line);
    if (line->entry == &people_owner_accepted_entry) fold_owner_accepted(line);
    if (line->entry == &people_person_added_entry) fold_person_added(line);
    if (line->entry == &people_person_removed_entry) fold_person_removed(line);
    if (line->entry == &people_invite_made_entry) fold_invite_made(line);
    if (line->entry == &people_invite_ended_entry) fold_invite_ended(line);
    if (line->entry == &people_person_sealed_entry) fold_person_sealed(line);
    if (line->entry == &people_invite_sealed_entry) fold_invite_sealed(line);
}

static uint32_t tail_length(const ev_entry *entry) {
    return entry->tail == EV_TAIL_RECORDS ? entry->tail_record_bytes : TEXT_BYTES;
}

static void write_line(ctest_t *test, const ev_entry *entry, const void *fixed, const void *tail) {
    if (line_count == line_limit) return;
    uint32_t tail_bytes = tail == NULL ? 0 : tail_length(entry);
    change_line *line = &lines[line_count++];
    memset(line, 0, sizeof *line);
    line->entry = entry;
    line->bytes = entry->fixed_bytes + tail_bytes;
    memcpy(line->payload, fixed, entry->fixed_bytes);
    if (tail != NULL) memcpy(line->payload + entry->fixed_bytes, tail, tail_bytes);
    CHECK_EQ_I64(test, evcat_layout(entry, line->payload, line->bytes), EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_values(entry, line->payload, line->bytes), EVCAT_VALID);
    fold(line);
}

static void write_owners(ctest_t *test, char address, uint16_t number) {
    const people_owners_set set = {.count = 1, .digest_key = number, .bytes = sizeof(people_owner)};
    people_owner owner;
    digest_of(address, number, owner.address_digest);
    write_line(test, &people_owners_set_entry, &set, &owner);
}

static void write_person(ctest_t *test, uint32_t person, char address) {
    people_person_added added = {.person = person, .address_bytes = TEXT_BYTES, .digest_key = OLD_NUMBER, .held = PEOPLE_SEALED,
        .seal_version = OLD_NUMBER, .key_sort = PEOPLE_KEY_OF_PERSON};
    const char text[TEXT_BYTES] = {OLD_NUMBER, address};
    digest_of(address, OLD_NUMBER, added.address_digest);
    write_line(test, &people_person_added_entry, &added, text);
}

static void write_invite(ctest_t *test, uint32_t invite, char address) {
    people_invite_made made = {.until_us = 1, .invite = invite, .by_person = OWNER, .address_bytes = TEXT_BYTES,
        .digest_key = OLD_NUMBER, .held = PEOPLE_SEALED, .seal_version = OLD_NUMBER, .key_sort = PEOPLE_KEY_OF_INVITATION};
    const char text[TEXT_BYTES] = {OLD_NUMBER, address};
    memset(made.code_digest, 'k', sizeof made.code_digest);
    digest_of(address, OLD_NUMBER, made.address_digest);
    write_line(test, &people_invite_made_entry, &made, text);
}

static void write_person_sealed(ctest_t *test, uint32_t person, char address, uint16_t number) {
    people_person_sealed sealed = {.person = person, .address_bytes = TEXT_BYTES, .digest_key = number, .held = PEOPLE_SEALED,
        .seal_version = NEW_NUMBER, .key_sort = PEOPLE_KEY_OF_PERSON,
        .by_person = number == NEW_NUMBER ? 0 : OWNER, .why = number == NEW_NUMBER ? PEOPLE_NEW_DIGEST_KEY : PEOPLE_NEW_TEXT};
    const char text[TEXT_BYTES] = {NEW_NUMBER, address};
    digest_of(address, number, sealed.address_digest);
    write_line(test, &people_person_sealed_entry, &sealed, text);
}

static void write_invite_sealed(ctest_t *test, uint32_t invite, char address, uint16_t number) {
    people_invite_sealed sealed = {.invite = invite, .address_bytes = TEXT_BYTES, .digest_key = number, .held = PEOPLE_SEALED,
        .seal_version = NEW_NUMBER, .key_sort = PEOPLE_KEY_OF_INVITATION,
        .by_person = number == NEW_NUMBER ? 0 : OWNER, .why = number == NEW_NUMBER ? PEOPLE_NEW_DIGEST_KEY : PEOPLE_NEW_TEXT};
    const char text[TEXT_BYTES] = {NEW_NUMBER, address};
    digest_of(address, number, sealed.address_digest);
    write_line(test, &people_invite_sealed_entry, &sealed, text);
}

static void write_old_lines(ctest_t *test) {
    const people_owner_accepted accepted = {.person = OWNER, .how = PEOPLE_BY_CODE};
    const people_person_removed removed = {.person = GONE, .by_person = OWNER, .why = PEOPLE_ERASED};
    const people_invite_ended ended = {.invite = ENDED_INVITE, .how = PEOPLE_INVITE_LATE};
    memset(&live, 0, sizeof live);
    line_count = 0;
    line_limit = LINES_MOST;
    write_owners(test, 'c', OLD_NUMBER);
    write_person(test, OWNER, 'c');
    write_line(test, &people_owner_accepted_entry, &accepted, NULL);
    write_person(test, GONE, 'e');
    write_person(test, GUEST, 'b');
    write_line(test, &people_person_removed_entry, &removed, NULL);
    write_invite(test, ENDED_INVITE, 'f');
    write_invite(test, OPEN_INVITE, 'a');
    write_line(test, &people_invite_ended_entry, &ended, NULL);
}

static void start_with_new_number(ctest_t *test) {
    for (uint32_t index = 0; index < live.members.count; index++) {
        const people_person *row = &live.members.rows[index];
        if (row->digest_key != NEW_NUMBER) write_person_sealed(test, row->person, row->address[1], NEW_NUMBER);
    }
    for (uint32_t index = 0; index < live.invites.count; index++) {
        const people_invite *row = &live.invites.rows[index];
        if (row->digest_key != NEW_NUMBER) write_invite_sealed(test, row->invite, row->address[1], NEW_NUMBER);
    }
    if (live.owners.digest_key != NEW_NUMBER) write_owners(test, 'c', NEW_NUMBER);
}

static void read_all_again(void) {
    memset(&live, 0, sizeof live);
    for (size_t index = 0; index < line_count; index++) fold(&lines[index]);
}

static uint32_t person_with(char address) {
    for (uint16_t number = OLD_NUMBER; number <= NEW_NUMBER; number++) {
        uint8_t digest[PEOPLE_DIGEST_BYTES];
        digest_of(address, number, digest);
        for (uint32_t index = 0; index < live.members.count; index++) {
            const people_person *row = &live.members.rows[index];
            if (same_address(number, digest, row->digest_key, row->address_digest)) return row->person;
        }
    }
    return 0;
}

static uint32_t invite_for(char address) {
    for (uint16_t number = OLD_NUMBER; number <= NEW_NUMBER; number++) {
        uint8_t digest[PEOPLE_DIGEST_BYTES];
        digest_of(address, number, digest);
        for (uint32_t index = 0; index < live.invites.count; index++) {
            const people_invite *row = &live.invites.rows[index];
            if (same_address(number, digest, row->digest_key, row->address_digest)) return row->invite;
        }
    }
    return 0;
}

static void expect_nothing_is_lost(ctest_t *test) {
    CHECK_EQ_U64(test, live.members.count, 2);
    CHECK_EQ_U64(test, live.invites.count, 1);
    CHECK_EQ_U64(test, person_with('c'), OWNER);
    CHECK_EQ_U64(test, person_with('b'), GUEST);
    CHECK_EQ_U64(test, person_with('a'), 0);
    CHECK_EQ_U64(test, person_with('e'), 0);
    CHECK_EQ_U64(test, invite_for('a'), OPEN_INVITE);
    CHECK_EQ_U64(test, invite_for('b'), 0);
    CHECK_EQ_U64(test, invite_for('f'), 0);
    CHECK_EQ_U64(test, person_row(OWNER)->owner, 1);
    CHECK_EQ_U64(test, person_row(GUEST)->owner, 0);
    CHECK(test, !on_the_list(person_row(GUEST)));
}

static void t_a_new_digest_key_loses_nobody_wherever_it_stops(ctest_t *test) {
    write_old_lines(test);
    size_t old_lines = line_count;
    expect_nothing_is_lost(test);
    start_with_new_number(test);
    CHECK_EQ_U64(test, line_count, old_lines + CHANGED_LINES);
    whole = live;
    for (size_t stop = 0; stop <= CHANGED_LINES; stop++) {
        write_old_lines(test);
        line_limit = old_lines + stop;
        start_with_new_number(test);
        read_all_again();
        expect_nothing_is_lost(test);
        line_limit = LINES_MOST;
        start_with_new_number(test);
        read_all_again();
        expect_nothing_is_lost(test);
        CHECK_EQ_U64(test, line_count, old_lines + CHANGED_LINES);
        CHECK_EQ_I64(test, memcmp(&live, &whole, sizeof live), 0);
    }
}

static void t_after_the_change_no_row_has_the_old_number(ctest_t *test) {
    write_old_lines(test);
    start_with_new_number(test);
    CHECK_EQ_U64(test, live.owners.digest_key, NEW_NUMBER);
    CHECK_EQ_U64(test, person_row(OWNER)->digest_key, NEW_NUMBER);
    CHECK_EQ_U64(test, person_row(GUEST)->digest_key, NEW_NUMBER);
    CHECK_EQ_U64(test, invite_row(OPEN_INVITE)->digest_key, NEW_NUMBER);
    CHECK(test, on_the_list(person_row(OWNER)));
}

static void t_a_list_of_owners_that_comes_too_early_takes_no_right(ctest_t *test) {
    write_old_lines(test);
    write_owners(test, 'c', NEW_NUMBER);
    CHECK(test, !on_the_list(person_row(OWNER)));
    expect_nothing_is_lost(test);
    start_with_new_number(test);
    CHECK(test, on_the_list(person_row(OWNER)));
    expect_nothing_is_lost(test);
}

static void t_a_new_address_replaces_the_old_one_and_gives_no_right(ctest_t *test) {
    write_old_lines(test);
    write_person_sealed(test, GUEST, 'g', OLD_NUMBER);
    CHECK_EQ_U64(test, person_with('g'), GUEST);
    CHECK_EQ_U64(test, person_with('b'), 0);
    CHECK_EQ_U64(test, person_row(GUEST)->seal_version, NEW_NUMBER);
    write_person_sealed(test, OWNER, 'h', OLD_NUMBER);
    CHECK_EQ_U64(test, person_row(OWNER)->owner, 1);
    write_person_sealed(test, GUEST, 'c', OLD_NUMBER);
    CHECK(test, on_the_list(person_row(GUEST)));
    CHECK_EQ_U64(test, person_row(GUEST)->owner, 0);
    write_owners(test, 'c', OLD_NUMBER);
    CHECK_EQ_U64(test, person_row(OWNER)->owner, 0);
    CHECK_EQ_U64(test, person_row(GUEST)->owner, 0);
}

static void t_who_is_gone_does_not_come_back(ctest_t *test) {
    write_old_lines(test);
    whole = live;
    write_person_sealed(test, GONE, 'e', NEW_NUMBER);
    write_invite_sealed(test, ENDED_INVITE, 'f', NEW_NUMBER);
    CHECK_EQ_I64(test, memcmp(&live, &whole, sizeof live), 0);
}

static void t_an_open_invitation_keeps_its_code_and_its_end(ctest_t *test) {
    write_old_lines(test);
    whole = live;
    const people_invite *before = &whole.invites.rows[0];
    start_with_new_number(test);
    const people_invite *after = invite_row(OPEN_INVITE);
    CHECK_EQ_U64(test, before->invite, OPEN_INVITE);
    CHECK_EQ_I64(test, memcmp(after->code_digest, before->code_digest, sizeof before->code_digest), 0);
    CHECK_EQ_I64(test, after->until_us, before->until_us);
    CHECK_EQ_U64(test, after->by_person, before->by_person);
    CHECK_EQ_U64(test, after->seal_version, NEW_NUMBER);
}

CTEST_SUITE("members_change",
            {"a_new_digest_key_loses_nobody_wherever_it_stops", t_a_new_digest_key_loses_nobody_wherever_it_stops},
            {"after_the_change_no_row_has_the_old_number", t_after_the_change_no_row_has_the_old_number},
            {"a_list_of_owners_that_comes_too_early_takes_no_right", t_a_list_of_owners_that_comes_too_early_takes_no_right},
            {"a_new_address_replaces_the_old_one_and_gives_no_right", t_a_new_address_replaces_the_old_one_and_gives_no_right},
            {"who_is_gone_does_not_come_back", t_who_is_gone_does_not_come_back},
            {"an_open_invitation_keeps_its_code_and_its_end", t_an_open_invitation_keeps_its_code_and_its_end})
