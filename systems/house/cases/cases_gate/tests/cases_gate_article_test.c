#include <string.h>

#include "ctest/ctest.h"
#include "systems/house/cases/cases_audit/tests/cases_audit_kit.h"
#include "systems/house/cases/cases_gate/tests/cases_gate_bench.h"
#include "systems/house/cases/cases_media/cases_media_show.h"
#include "systems/house/foreign/house_foreign.h"
#include "systems/house/shared/house_access/house_access.h"

enum { SECRET = 600, MISSING = 700, FILES = CASES_MEDIA_ARTICLE_FILES };

typedef struct who_row {
    uint32_t article;
    uint32_t person;
    uint32_t add_why;
    uint32_t get_why;
} who_row;

static const who_row who_rows[] = {
    {GATE_ARTICLE, GATE_OWNER, CASES_WHY_ALLOWED, CASES_WHY_ALLOWED},   {GATE_ARTICLE, GATE_STAFF, CASES_WHY_NO_ACCESS, CASES_WHY_ALLOWED},
    {GATE_ARTICLE, GATE_GONE, CASES_WHY_NO_PERSON, CASES_WHY_NO_PERSON}, {GATE_ARTICLE, GATE_TWIN, CASES_WHY_TWO_PEOPLE, CASES_WHY_TWO_PEOPLE},
    {SECRET, GATE_OWNER, CASES_WHY_ALLOWED, CASES_WHY_ALLOWED},          {SECRET, GATE_STAFF, CASES_WHY_NO_ACCESS, CASES_WHY_NO_ACCESS},
    {SECRET, GATE_VIEWER, CASES_WHY_NO_ACCESS, CASES_WHY_NO_ACCESS},     {SECRET, GATE_GONE, CASES_WHY_NO_PERSON, CASES_WHY_NO_PERSON},
};

static void ready(ctest_t *test) {
    CHECK(test, gate_reset());
    gate_article(GATE_ARTICLE, HOUSE_ARTICLE_STAFF);
    gate_article(SECRET, HOUSE_ARTICLE_OWNERS);
}

static upload_answer no_of(ctest_t *test, uint32_t why) {
    upload_answer answer = {0};
    CHECK_EQ_U64(test, gate_why(), why);
    CHECK_EQ_U64(test, gate_count(CASES_UPLOAD_SERVE), 0);
    CHECK(test, gate_output(CASES_UPLOAD_ANSWER, &answer, sizeof answer));
    answer.conn = 0;
    return answer;
}

static void t_owners_add_and_whoever_reads_the_article_sees_its_file(ctest_t *test) {
    for (uint32_t index = 0; index < sizeof who_rows / sizeof who_rows[0]; index++) {
        const who_row *row = &who_rows[index];
        uint32_t media = 0;
        ready(test);
        media = gate_article_item(row->article, GATE_OWNER);
        CHECK(test, media != 0u);
        CHECK_EQ_U64(test, gate_article_item(row->article, row->person) != 0u, row->add_why == CASES_WHY_ALLOWED);
        CHECK_EQ_U64(test, gate_why(), row->add_why);
        gate_ask(UPLOAD_ASK_GET, media, gate_emails[row->person]);
        CHECK_EQ_U64(test, gate_why(), row->get_why);
        CHECK_EQ_U64(test, gate_count(CASES_UPLOAD_SERVE), row->get_why == CASES_WHY_ALLOWED);
    }
}

static void t_every_no_is_the_answer_for_an_unknown_number(ctest_t *test) {
    upload_answer unknown;
    upload_answer refused;
    uint32_t media = 0;
    ready(test);
    media = gate_article_item(SECRET, GATE_OWNER);
    gate_ask(UPLOAD_ASK_GET, media + 1u, gate_emails[GATE_STAFF]);
    unknown = no_of(test, CASES_WHY_NO_FILE);
    gate_ask(UPLOAD_ASK_GET, media, gate_emails[GATE_STAFF]);
    refused = no_of(test, CASES_WHY_NO_ACCESS);
    CHECK_EQ_I64(test, memcmp(&unknown, &refused, sizeof unknown), 0);
    gate_open_article(MISSING, 5, UPLOAD_KIND_IMAGE, gate_emails[GATE_STAFF]);
    refused = no_of(test, CASES_WHY_NO_FILE);
    CHECK_EQ_I64(test, memcmp(&unknown, &refused, sizeof unknown), 0);
    gate_open_article(SECRET, 5, UPLOAD_KIND_IMAGE, gate_emails[GATE_STAFF]);
    refused = no_of(test, CASES_WHY_NO_ACCESS);
    CHECK_EQ_I64(test, memcmp(&unknown, &refused, sizeof unknown), 0);
}

static void t_the_access_of_the_article_counts_at_each_request(ctest_t *test) {
    uint32_t media = 0;
    ready(test);
    media = gate_article_item(GATE_ARTICLE, GATE_OWNER);
    CHECK(test, gate_permit(media, GATE_STAFF) != 0u);
    gate_article(GATE_ARTICLE, HOUSE_ARTICLE_OWNERS);
    CHECK_EQ_U64(test, gate_permit(media, GATE_STAFF), 0);
    CHECK_EQ_U64(test, gate_why(), CASES_WHY_NO_ACCESS);
    CHECK(test, gate_permit(media, GATE_OWNER) != 0u);
    gate_article(GATE_ARTICLE, HOUSE_ARTICLE_STAFF);
    CHECK(test, gate_permit(media, GATE_STAFF) != 0u);
}

static void t_an_article_and_a_case_of_one_number_share_nothing(ctest_t *test) {
    uint32_t of_case = 0;
    uint32_t of_article = 0;
    ready(test);
    gate_article(GATE_ARTICLE, HOUSE_ARTICLE_OWNERS);
    of_case = gate_item(GATE_OWNER);
    of_article = gate_article_item(GATE_ARTICLE, GATE_OWNER);
    CHECK(test, gate_permit(of_case, GATE_VIEWER) != 0u);
    CHECK_EQ_U64(test, gate_permit(of_article, GATE_VIEWER), 0);
    gate_article(GATE_ARTICLE, HOUSE_ARTICLE_STAFF);
    gate_grant(GATE_CASE, GATE_VIEWER, CASES_LEVEL_REVOKED, 0);
    CHECK_EQ_U64(test, gate_permit(of_case, GATE_VIEWER), 0);
    CHECK(test, gate_permit(of_article, GATE_VIEWER) != 0u);
    gate_remove(of_case, GATE_ARTICLE);
    CHECK_EQ_U64(test, gate_count(CASES_UPLOAD_SWEEP), 0);
    CHECK(test, gate_permit(of_case, GATE_OWNER) != 0u);
    gate_erase(GATE_CASE);
    CHECK_EQ_U64(test, gate_permit(of_case, GATE_OWNER), 0);
    CHECK(test, gate_permit(of_article, GATE_OWNER) != 0u);
    CHECK_EQ_U64(test, gate_fate(), CASES_MEDIA_USED);
}

static void audit(cases_audit_book *rows) {
    cases_media_seen seen = {0};
    ev_head head = {.len = sizeof seen, .kind = CASES_MEDIA_SEEN, .seq = 1, .time_us = gate_time_us};
    if (gate_output(CASES_MEDIA_SEEN, &seen, sizeof seen)) (void)audit_kit_fold(rows, &head, &seen);
}

static void t_list_audit_and_sweep_tell_the_article_from_the_case(ctest_t *test) {
    static cases_audit_book rows;
    uint32_t of_article = 0;
    memset(&rows, 0, sizeof rows);
    ready(test);
    of_article = gate_article_item(GATE_ARTICLE, GATE_OWNER);
    audit(&rows);
    CHECK_EQ_U64(test, cases_media_case_files(gate_media(), GATE_CASE), 0);
    CHECK_EQ_U64(test, cases_audit_newest(&rows, false, 0)->case_id, 0);
    CHECK(test, gate_permit(of_article, GATE_OWNER) != 0u);
    audit(&rows);
    CHECK_EQ_U64(test, cases_audit_held(&rows, false), 1);
    CHECK(test, gate_item(GATE_OWNER) != 0u);
    audit(&rows);
    CHECK_EQ_U64(test, cases_audit_newest(&rows, false, 0)->case_id, GATE_CASE);
    CHECK_EQ_U64(test, cases_media_case_files(gate_media(), GATE_CASE), 1);
    ready(test);
    CHECK(test, gate_article_item(GATE_ARTICLE, GATE_OWNER) != 0u);
    gate_erase(GATE_CASE);
    CHECK_EQ_U64(test, gate_count(CASES_UPLOAD_SWEEP), 0);
}

static void t_an_article_for_owners_only_cuts_the_open_view_of_staff(ctest_t *test) {
    upload_revoked cut = {0};
    uint64_t staff = 0;
    uint32_t media = 0;
    ready(test);
    media = gate_article_item(GATE_ARTICLE, GATE_OWNER);
    staff = gate_permit(media, GATE_STAFF);
    CHECK(test, staff != 0u && gate_permit(media, GATE_OWNER) != 0u);
    gate_set_article(SECRET, HOUSE_ARTICLE_OWNERS);
    CHECK_EQ_U64(test, gate_count(CASES_CLOCK_WAKE), 0);
    gate_set_article(GATE_ARTICLE, HOUSE_ARTICLE_OWNERS);
    CHECK_EQ_U64(test, gate_count(CASES_CLOCK_WAKE), 1);
    gate_tick();
    CHECK_EQ_U64(test, gate_count(CASES_UPLOAD_REVOKED), 1);
    CHECK(test, gate_output(CASES_UPLOAD_REVOKED, &cut, sizeof cut));
    CHECK_EQ_U64(test, cut.conn, staff);
    gate_tick();
    CHECK_EQ_U64(test, gate_count(CASES_UPLOAD_REVOKED), 0);
}

static void t_a_new_article_with_the_number_of_a_case_wakes_nobody(ctest_t *test) {
    uint32_t media = 0;
    ready(test);
    media = gate_item(GATE_OWNER);
    CHECK(test, gate_permit(media, GATE_STAFF) != 0u);
    gate_set_article(GATE_CASE, HOUSE_ARTICLE_OWNERS);
    CHECK_EQ_U64(test, gate_count(CASES_CLOCK_WAKE), 0);
    gate_tick();
    CHECK_EQ_U64(test, gate_count(CASES_UPLOAD_REVOKED), 0);
}

static void t_a_removed_file_is_gone_at_once_and_only_that_file(ctest_t *test) {
    uint32_t media = 0;
    uint32_t other = 0;
    ready(test);
    media = gate_article_item(GATE_ARTICLE, GATE_OWNER);
    other = gate_article_item(GATE_ARTICLE, GATE_OWNER);
    CHECK(test, gate_permit(media, GATE_STAFF) != 0u && gate_permit(other, GATE_STAFF) != 0u);
    gate_remove(media, SECRET);
    CHECK_EQ_U64(test, gate_count(CASES_UPLOAD_SWEEP) + gate_count(CASES_UPLOAD_REVOKED), 0);
    gate_remove(media, GATE_ARTICLE);
    CHECK_EQ_U64(test, gate_count(CASES_UPLOAD_REVOKED), 1);
    CHECK_EQ_U64(test, gate_count(CASES_UPLOAD_SWEEP), 1);
    CHECK_EQ_U64(test, gate_permit(media, GATE_OWNER), 0);
    CHECK_EQ_U64(test, gate_why(), CASES_WHY_ERASED);
    CHECK(test, gate_permit(other, GATE_STAFF) != 0u);
    CHECK_EQ_U64(test, gate_fate(), CASES_MEDIA_USED);
    gate_remove(other, GATE_ARTICLE);
    CHECK_EQ_U64(test, gate_fate(), CASES_MEDIA_ERASED);
}

static void t_an_article_takes_twenty_files_and_a_removal_frees_a_place(ctest_t *test) {
    uint32_t last = 0;
    ready(test);
    for (uint32_t index = 0; index < FILES; index++) {
        last = gate_article_item(GATE_ARTICLE, GATE_OWNER);
        CHECK(test, last != 0u);
    }
    CHECK_EQ_U64(test, gate_article_item(GATE_ARTICLE, GATE_OWNER), 0);
    CHECK_EQ_U64(test, gate_status(), 507);
    CHECK_EQ_U64(test, gate_why(), CASES_WHY_FULL);
    CHECK(test, gate_article_item(SECRET, GATE_OWNER) != 0u);
    CHECK(test, gate_item(GATE_OWNER) != 0u);
    gate_remove(last, GATE_ARTICLE);
    CHECK(test, gate_article_item(GATE_ARTICLE, GATE_OWNER) != 0u);
}

static void t_nobody_saves_the_original_of_an_article_file(ctest_t *test) {
    ready(test);
    gate_ask(UPLOAD_ASK_ORIGINAL, gate_article_item(GATE_ARTICLE, GATE_OWNER), gate_emails[GATE_OWNER]);
    (void)no_of(test, CASES_WHY_NO_ACCESS);
    CHECK_EQ_U64(test, gate_status(), 404);
}

static void t_the_route_for_exports_refuses_an_article_file(ctest_t *test) {
    ready(test);
    gate_ask(UPLOAD_ASK_EXPORT, gate_article_item(GATE_ARTICLE, GATE_OWNER), gate_emails[GATE_OWNER]);
    (void)no_of(test, CASES_WHY_NO_FILE);
    CHECK_EQ_U64(test, gate_status(), 404);
    CHECK_EQ_U64(test, gate_count(CASES_UPLOAD_SERVE), 0);
}

static void t_who_is_no_owner_any_more_cannot_finish_an_upload(ctest_t *test) {
    people_owners_seeded nobody = {0};
    cases_article_upload opened = {0};
    ready(test);
    gate_open_article(GATE_ARTICLE, 5, UPLOAD_KIND_IMAGE, gate_emails[GATE_OWNER]);
    CHECK(test, gate_output(CASES_ARTICLE_UPLOAD, &opened, sizeof opened));
    CHECK_EQ_U64(test, gate_status(), 200);
    gate_deliver(HOUSE_FOREIGN_PEOPLE_OWNERS_SEEDED, &nobody, sizeof nobody);
    gate_store(opened.upload, 5, UPLOAD_TYPE_JPEG, UPLOAD_PUT_OK);
    CHECK_EQ_U64(test, gate_status(), 404);
    CHECK_EQ_U64(test, gate_count(CASES_MEDIA_SET), 0);
}

static void t_an_older_version_shows_the_stored_file_to_owners_only(ctest_t *test) {
    cases_media_set item = {0};
    ready(test);
    CHECK(test, gate_article_item(GATE_ARTICLE, GATE_OWNER) != 0u);
    CHECK(test, gate_output(CASES_MEDIA_SET, &item, sizeof item));
    CHECK_EQ_U64(test, item.owner_kind, CASES_OWNER_ARTICLE);
    CHECK_EQ_U64(test, item.owner, GATE_ARTICLE);
    CHECK_EQ_U64(test, item.scope, CASES_SCOPE_OWNERS);
    CHECK(test, gate_replay());
}

CTEST_SUITE("cases_gate_article",
            {"owners_add_and_whoever_reads_the_article_sees_its_file", t_owners_add_and_whoever_reads_the_article_sees_its_file},
            {"every_no_is_the_answer_for_an_unknown_number", t_every_no_is_the_answer_for_an_unknown_number},
            {"the_access_of_the_article_counts_at_each_request", t_the_access_of_the_article_counts_at_each_request},
            {"an_article_and_a_case_of_one_number_share_nothing", t_an_article_and_a_case_of_one_number_share_nothing},
            {"list_audit_and_sweep_tell_the_article_from_the_case", t_list_audit_and_sweep_tell_the_article_from_the_case},
            {"a_removed_file_is_gone_at_once_and_only_that_file", t_a_removed_file_is_gone_at_once_and_only_that_file},
            {"an_article_takes_twenty_files_and_a_removal_frees_a_place", t_an_article_takes_twenty_files_and_a_removal_frees_a_place},
            {"the_route_for_exports_refuses_an_article_file", t_the_route_for_exports_refuses_an_article_file},
            {"an_article_for_owners_only_cuts_the_open_view_of_staff", t_an_article_for_owners_only_cuts_the_open_view_of_staff},
            {"a_new_article_with_the_number_of_a_case_wakes_nobody", t_a_new_article_with_the_number_of_a_case_wakes_nobody},
            {"nobody_saves_the_original_of_an_article_file", t_nobody_saves_the_original_of_an_article_file},
            {"who_is_no_owner_any_more_cannot_finish_an_upload", t_who_is_no_owner_any_more_cannot_finish_an_upload},
            {"an_older_version_shows_the_stored_file_to_owners_only", t_an_older_version_shows_the_stored_file_to_owners_only})
