#include <string.h>

#include "ctest/ctest.h"
#include "systems/house/cases/cases_gate/tests/cases_gate_bench.h"
#include "systems/house/foreign/house_foreign.h"

static uint32_t media;

static void ready(ctest_t *test) {
    CHECK(test, gate_reset());
    media = gate_item(GATE_STAFF);
    CHECK(test, media != 0u);
}

static uint64_t original_of(uint32_t person) {
    upload_serve serve = {0};
    gate_ask(UPLOAD_ASK_ORIGINAL, media, gate_emails[person]);
    return gate_output(CASES_UPLOAD_SERVE, &serve, sizeof serve) ? serve.conn : 0u;
}

static void t_an_owner_gets_the_stored_file_with_its_own_audit_act(ctest_t *test) {
    upload_serve serve = {0};
    cases_media_seen seen = {0};
    ready(test);
    gate_ask(UPLOAD_ASK_ORIGINAL, media, gate_emails[GATE_OWNER]);
    CHECK(test, gate_output(CASES_UPLOAD_SERVE, &serve, sizeof serve));
    CHECK(test, gate_output(CASES_MEDIA_SEEN, &seen, sizeof seen));
    CHECK_EQ_U64(test, serve.media, media);
    CHECK_EQ_U64(test, serve.bytes, 5);
    CHECK_EQ_U64(test, serve.store, UPLOAD_STORE_MEDIA);
    CHECK_EQ_U64(test, seen.act, CASES_MEDIA_ORIGINAL);
    CHECK_EQ_U64(test, seen.why, CASES_WHY_ALLOWED);
    CHECK_EQ_U64(test, seen.person, GATE_OWNER);
    CHECK_EQ_U64(test, seen.owner, GATE_CASE);
}

static upload_answer no_of(ctest_t *test, uint32_t number, uint32_t person, uint32_t why) {
    upload_answer answer = {0};
    cases_media_seen seen = {0};
    gate_ask(UPLOAD_ASK_ORIGINAL, number, gate_emails[person]);
    CHECK_EQ_U64(test, gate_count(CASES_UPLOAD_SERVE), 0);
    CHECK(test, gate_output(CASES_UPLOAD_ANSWER, &answer, sizeof answer));
    CHECK(test, gate_output(CASES_MEDIA_SEEN, &seen, sizeof seen));
    CHECK_EQ_U64(test, seen.act, CASES_MEDIA_ORIGINAL);
    CHECK_EQ_U64(test, seen.why, why);
    answer.conn = 0;
    return answer;
}

static void t_staff_who_may_view_get_the_404_of_an_unknown_file(ctest_t *test) {
    upload_answer unknown;
    upload_answer refused;
    ready(test);
    CHECK(test, gate_permit(media, GATE_STAFF) != 0u);
    CHECK(test, gate_permit(media, GATE_VIEWER) != 0u);
    unknown = no_of(test, media + 1u, GATE_STAFF, CASES_WHY_NO_FILE);
    CHECK_EQ_U64(test, unknown.status, 404);
    refused = no_of(test, media, GATE_STAFF, CASES_WHY_NO_ACCESS);
    CHECK_EQ_I64(test, memcmp(&unknown, &refused, sizeof unknown), 0);
    refused = no_of(test, media, GATE_VIEWER, CASES_WHY_NO_ACCESS);
    CHECK_EQ_I64(test, memcmp(&unknown, &refused, sizeof unknown), 0);
    gate_erase(GATE_CASE);
    refused = no_of(test, media, GATE_OWNER, CASES_WHY_ERASED);
    CHECK_EQ_I64(test, memcmp(&unknown, &refused, sizeof unknown), 0);
}

static void t_an_owner_who_becomes_staff_keeps_the_view_only(ctest_t *test) {
    people_owners_seeded nobody = {0};
    upload_revoked cut = {0};
    uint64_t original = 0;
    ready(test);
    gate_grant(GATE_CASE, GATE_OWNER, CASES_LEVEL_VIEW, 0);
    CHECK(test, gate_permit(media, GATE_OWNER) != 0u);
    original = original_of(GATE_OWNER);
    CHECK(test, original != 0u);
    gate_deliver(HOUSE_FOREIGN_PEOPLE_OWNERS_SEEDED, &nobody, sizeof nobody);
    CHECK_EQ_U64(test, gate_count(CASES_UPLOAD_REVOKED), 1);
    CHECK(test, gate_output(CASES_UPLOAD_REVOKED, &cut, sizeof cut));
    CHECK_EQ_U64(test, cut.conn, original);
    CHECK_EQ_U64(test, original_of(GATE_OWNER), 0);
    CHECK(test, gate_permit(media, GATE_OWNER) != 0u);
}

CTEST_SUITE("cases_gate_original",
            {"an_owner_gets_the_stored_file_with_its_own_audit_act", t_an_owner_gets_the_stored_file_with_its_own_audit_act},
            {"staff_who_may_view_get_the_404_of_an_unknown_file", t_staff_who_may_view_get_the_404_of_an_unknown_file},
            {"an_owner_who_becomes_staff_keeps_the_view_only", t_an_owner_who_becomes_staff_keeps_the_view_only})
