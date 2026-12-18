#include <string.h>

#include "ctest/ctest.h"
#include "systems/house/cases/cases_gate/tests/cases_gate_bench.h"
#include "systems/house/cases/cases_words/cases_words.h"
#include "systems/house/foreign/house_foreign.h"

static const int64_t day_us = 86400000000;
static const int64_t permit_us = (int64_t)CASES_MEDIA_PERMIT_MS * 1000;

static uint32_t media;

static void ready(ctest_t *test) {
    CHECK(test, gate_reset());
    media = gate_item(GATE_OWNER);
    CHECK(test, media != 0u);
}

static void check_cut(ctest_t *test, uint64_t conn) {
    upload_revoked cut = {0};
    CHECK_EQ_U64(test, gate_count(CASES_UPLOAD_REVOKED), 1);
    CHECK(test, gate_output(CASES_UPLOAD_REVOKED, &cut, sizeof cut));
    CHECK_EQ_U64(test, cut.conn, conn);
    CHECK_EQ_U64(test, cut.starts, GATE_STARTS);
}

static void t_a_revoked_grant_cuts_only_that_persons_permit(ctest_t *test) {
    cases_access_set revoke = {.case_id = GATE_CASE, .person = GATE_VIEWER, .editor = GATE_OWNER, .level = CASES_LEVEL_REVOKED};
    cases_access_set other = {.case_id = GATE_OTHER_CASE, .person = GATE_STAFF, .editor = GATE_OWNER, .level = CASES_LEVEL_REVOKED};
    uint64_t conn = 0;
    ready(test);
    CHECK(test, gate_permit(media, GATE_STAFF) != 0u);
    conn = gate_permit(media, GATE_VIEWER);
    CHECK(test, gate_permit(media, GATE_OWNER) != 0u);
    gate_deliver(CASES_ACCESS_SET, &other, sizeof other);
    CHECK_EQ_U64(test, gate_count(CASES_UPLOAD_REVOKED), 0);
    gate_deliver(CASES_ACCESS_SET, &revoke, sizeof revoke);
    check_cut(test, conn);
    gate_deliver(CASES_ACCESS_SET, &revoke, sizeof revoke);
    CHECK_EQ_U64(test, gate_count(CASES_UPLOAD_REVOKED), 0);
    CHECK_EQ_U64(test, cases_media_permits_left(gate_desk(), gate_time_us), CASES_MEDIA_PERMITS - 3);
}

static void t_a_removed_person_and_a_changed_owner_lose_theirs(ctest_t *test) {
    people_removed removed = {.person = GATE_STAFF};
    people_owners_seeded nobody = {0};
    uint64_t conn = 0;
    ready(test);
    conn = gate_permit(media, GATE_STAFF);
    gate_deliver(HOUSE_FOREIGN_PEOPLE_REMOVED, &removed, sizeof removed);
    check_cut(test, conn);
    conn = gate_permit(media, GATE_OWNER);
    gate_deliver(HOUSE_FOREIGN_PEOPLE_OWNERS_SEEDED, &nobody, sizeof nobody);
    check_cut(test, conn);
}

static void new_email(uint32_t person, const char *email) {
    static unsigned char payload[sizeof(people_email_set) + 64];
    uint32_t length = strlen(email) & UINT32_MAX;
    people_email_set event = {.person = person, .email_bytes = length & UINT16_MAX};
    memcpy(payload, &event, sizeof event);
    memcpy(payload + sizeof event, email, length);
    gate_deliver(HOUSE_FOREIGN_PEOPLE_EMAIL_SET, payload, sizeof event + length);
}

static void t_a_new_email_cuts_the_old_ones_permits_even_of_an_owner(ctest_t *test) {
    uint64_t conn = 0;
    ready(test);
    CHECK(test, gate_permit(media, GATE_VIEWER) != 0u);
    conn = gate_permit(media, GATE_STAFF);
    new_email(GATE_STAFF, "staff-new@example.com");
    check_cut(test, conn);
    conn = gate_permit(media, GATE_OWNER);
    new_email(GATE_OWNER, "Owner@example.com");
    check_cut(test, conn);
    CHECK(test, gate_permit(media, GATE_OWNER) != 0u);
    CHECK_EQ_U64(test, gate_why(), CASES_WHY_ALLOWED);
}

static void t_erasing_a_case_cuts_its_permits_and_asks_for_a_sweep(ctest_t *test) {
    cases_erased erased = {.target = GATE_CASE, .editor = GATE_OWNER, .target_kind = CASES_TARGET_CASE, .reason_bytes = 1};
    cases_erased empty = {.target = GATE_OTHER_CASE, .editor = GATE_OWNER, .target_kind = CASES_TARGET_CASE, .reason_bytes = 1};
    cases_erased profile = {.target = GATE_CASE, .editor = GATE_OWNER, .target_kind = CASES_TARGET_PROFILE, .reason_bytes = 1};
    upload_sweep sweep = {0};
    uint64_t conn = 0;
    ready(test);
    conn = gate_permit(media, GATE_OWNER);
    gate_deliver(CASES_ERASED, &empty, sizeof empty);
    CHECK_EQ_U64(test, gate_count(CASES_UPLOAD_REVOKED) + gate_count(CASES_UPLOAD_SWEEP), 0);
    gate_deliver(CASES_ERASED, &profile, sizeof profile);
    CHECK_EQ_U64(test, gate_count(CASES_UPLOAD_REVOKED) + gate_count(CASES_UPLOAD_SWEEP), 0);
    gate_deliver(CASES_ERASED, &erased, sizeof erased);
    check_cut(test, conn);
    CHECK_EQ_U64(test, gate_count(CASES_UPLOAD_SWEEP), 1);
    CHECK(test, gate_output(CASES_UPLOAD_SWEEP, &sweep, sizeof sweep));
    CHECK_EQ_U64(test, sweep.starts, GATE_STARTS);
}

static void t_an_old_permit_is_still_cut_until_its_place_is_taken(ctest_t *test) {
    uint64_t conn = 0;
    ready(test);
    conn = gate_permit(media, GATE_VIEWER);
    gate_at(gate_time_us + permit_us);
    CHECK(test, gate_permit(media, GATE_OWNER) != 0u);
    gate_grant(GATE_CASE, GATE_VIEWER, CASES_LEVEL_REVOKED, 0);
    check_cut(test, conn);
}

static void t_a_tick_cuts_a_grant_that_ended_with_its_day(ctest_t *test) {
    int32_t today = cases_words_today(gate_time_us);
    uint64_t conn = 0;
    ready(test);
    gate_grant(GATE_CASE, GATE_VIEWER, CASES_LEVEL_VIEW, today);
    conn = gate_permit(media, GATE_VIEWER);
    CHECK(test, conn != 0u && gate_permit(media, GATE_OWNER) != 0u);
    gate_tick();
    CHECK_EQ_U64(test, gate_count(CASES_UPLOAD_REVOKED), 0);
    gate_at(gate_time_us + day_us);
    gate_tick();
    check_cut(test, conn);
}

static void t_a_tick_with_nothing_to_cut_writes_nothing(ctest_t *test) {
    ready(test);
    gate_tick();
    CHECK_EQ_U64(test, gate_outputs(), 0);
    CHECK(test, gate_permit(media, GATE_OWNER) != 0u);
    gate_tick();
    CHECK_EQ_U64(test, gate_outputs(), 0);
    CHECK(test, cases_media_permits_held(gate_desk()));
}

CTEST_SUITE("cases_gate_recheck",
            {"a_revoked_grant_cuts_only_that_persons_permit", t_a_revoked_grant_cuts_only_that_persons_permit},
            {"a_removed_person_and_a_changed_owner_lose_theirs", t_a_removed_person_and_a_changed_owner_lose_theirs},
            {"a_new_email_cuts_the_old_ones_permits_even_of_an_owner", t_a_new_email_cuts_the_old_ones_permits_even_of_an_owner},
            {"erasing_a_case_cuts_its_permits_and_asks_for_a_sweep", t_erasing_a_case_cuts_its_permits_and_asks_for_a_sweep},
            {"a_tick_cuts_a_grant_that_ended_with_its_day", t_a_tick_cuts_a_grant_that_ended_with_its_day},
            {"a_tick_with_nothing_to_cut_writes_nothing", t_a_tick_with_nothing_to_cut_writes_nothing},
            {"an_old_permit_is_still_cut_until_its_place_is_taken", t_an_old_permit_is_still_cut_until_its_place_is_taken})
