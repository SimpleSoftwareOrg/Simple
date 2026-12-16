#include <string.h>

#include "ctest/ctest.h"
#include "systems/house/cases/cases_gate/tests/cases_gate_bench.h"
#include "systems/house/foreign/house_foreign.h"

enum { EXPORT_STREAM = 41, EXPORT_BYTES = 700, HASH_SEED = 0xE1 };

static const int64_t hour_us = 3600000000;

static void make(uint32_t case_id, uint32_t editor, uint8_t outcome) {
    export_write write = {.starts = GATE_STARTS, .stream = EXPORT_STREAM, .case_id = case_id, .editor = editor};
    export_written written = {.starts = GATE_STARTS, .stream = EXPORT_STREAM, .bytes = EXPORT_BYTES, .outcome = outcome};
    memset(written.hash, HASH_SEED, sizeof written.hash);
    (void)gate_fold(CASES_EXPORT_WRITE, &write, sizeof write);
    if (outcome != UINT8_MAX) (void)gate_fold(CASES_EXPORT_WRITTEN, &written, sizeof written);
}

static void ready(ctest_t *test) {
    CHECK(test, gate_reset());
    make(GATE_CASE, GATE_OWNER, EXPORT_OK);
}

static void check_no(ctest_t *test, uint32_t status, uint32_t why) {
    CHECK_EQ_U64(test, gate_status(), status);
    CHECK_EQ_U64(test, gate_why(), why);
    CHECK_EQ_U64(test, gate_count(CASES_UPLOAD_SERVE), 0);
}

static uint64_t download(void) {
    upload_serve serve = {0};
    gate_ask(UPLOAD_ASK_EXPORT, GATE_CASE, gate_emails[GATE_OWNER]);
    return gate_output(CASES_UPLOAD_SERVE, &serve, sizeof serve) ? serve.conn : 0u;
}

static void t_an_owner_gets_the_finished_export(ctest_t *test) {
    unsigned char served[sizeof(upload_serve) + CASES_HASH_BYTES] = {0};
    upload_serve serve = {0};
    cases_media_seen seen = {0};
    ready(test);
    gate_ask(UPLOAD_ASK_EXPORT, GATE_CASE, gate_emails[GATE_OWNER]);
    CHECK(test, gate_output(CASES_UPLOAD_SERVE, served, sizeof served));
    memcpy(&serve, served, sizeof serve);
    CHECK_EQ_U64(test, serve.store, UPLOAD_STORE_EXPORTS);
    CHECK_EQ_U64(test, serve.type, UPLOAD_TYPE_MARKDOWN);
    CHECK_EQ_U64(test, serve.media, GATE_CASE);
    CHECK_EQ_U64(test, serve.bytes, EXPORT_BYTES);
    CHECK_EQ_U64(test, serve.parts, 1);
    CHECK_EQ_U64(test, served[sizeof serve], HASH_SEED);
    CHECK_EQ_U64(test, served[sizeof served - 1], HASH_SEED);
    CHECK(test, gate_output(CASES_MEDIA_SEEN, &seen, sizeof seen));
    CHECK_EQ_U64(test, seen.act, CASES_MEDIA_EXPORT);
    CHECK_EQ_U64(test, seen.person, GATE_OWNER);
    CHECK_EQ_U64(test, seen.owner, GATE_CASE);
    CHECK_EQ_U64(test, seen.media, 0);
    CHECK_EQ_U64(test, seen.why, CASES_WHY_ALLOWED);
}

typedef struct refused_row {
    uint32_t case_id;
    uint32_t person;
    uint32_t why;
} refused_row;

static const refused_row refused_rows[] = {{GATE_CASE, GATE_STAFF, CASES_WHY_NO_ACCESS},       {GATE_CASE, GATE_VIEWER, CASES_WHY_NO_ACCESS},
                                           {GATE_OTHER_CASE, GATE_STAFF, CASES_WHY_NO_ACCESS}, {GATE_CASE, GATE_GONE, CASES_WHY_NO_PERSON},
                                           {GATE_CASE, GATE_TWIN, CASES_WHY_TWO_PEOPLE},       {999, GATE_STAFF, CASES_WHY_NO_FILE},
                                           {999, GATE_OWNER, CASES_WHY_NO_FILE},               {0, GATE_OWNER, CASES_WHY_NO_FILE}};

static void t_everybody_else_gets_the_one_404_and_the_audit_says_why(ctest_t *test) {
    ready(test);
    for (uint32_t index = 0; index < sizeof refused_rows / sizeof refused_rows[0]; index++) {
        gate_ask(UPLOAD_ASK_EXPORT, refused_rows[index].case_id, gate_emails[refused_rows[index].person]);
        check_no(test, 404, refused_rows[index].why);
    }
    gate_erase(GATE_CASE);
    CHECK_EQ_U64(test, download(), 0);
    check_no(test, 404, CASES_WHY_ERASED);
}

static void t_an_owner_without_a_file_is_told_to_make_it_again(ctest_t *test) {
    ev_started started = {.starts = GATE_STARTS};
    CHECK(test, gate_reset());
    CHECK_EQ_U64(test, download(), 0);
    check_no(test, 409, CASES_WHY_NO_FILE);
    make(GATE_CASE, GATE_OWNER, UINT8_MAX);
    CHECK_EQ_U64(test, download(), 0);
    check_no(test, 409, CASES_WHY_NO_FILE);
    make(GATE_CASE, GATE_OWNER, EXPORT_TOO_BIG);
    CHECK_EQ_U64(test, download(), 0);
    check_no(test, 409, CASES_WHY_NO_FILE);
    make(GATE_CASE, GATE_OWNER, EXPORT_OK);
    CHECK(test, download() != 0u);
    (void)gate_fold(EV_KIND_STARTED, &started, sizeof started);
    CHECK_EQ_U64(test, download(), 0);
    check_no(test, 409, CASES_WHY_NO_FILE);
}

static void t_the_file_ends_at_the_time_the_tool_named(ctest_t *test) {
    int64_t until_us = 0;
    ready(test);
    until_us = cases_export_until(gate_time_us);
    CHECK(test, until_us > gate_time_us + 11 * hour_us && until_us <= gate_time_us + 24 * hour_us);
    gate_at(until_us - 1);
    CHECK(test, download() != 0u);
    gate_at(until_us);
    CHECK_EQ_U64(test, download(), 0);
    check_no(test, 409, CASES_WHY_NO_FILE);
}

static void check_cut(ctest_t *test, uint64_t conn) {
    upload_revoked cut = {0};
    CHECK(test, conn != 0u);
    CHECK_EQ_U64(test, gate_count(CASES_UPLOAD_REVOKED), 1);
    CHECK(test, gate_output(CASES_UPLOAD_REVOKED, &cut, sizeof cut));
    CHECK_EQ_U64(test, cut.conn, conn);
}

static void t_a_dropped_file_ends_its_download_only(ctest_t *test) {
    export_drop drop = {.starts = GATE_STARTS};
    uint32_t media = 0;
    uint64_t conn = 0;
    ready(test);
    media = gate_item(GATE_OWNER);
    CHECK(test, gate_permit(media, GATE_OWNER) != 0u);
    conn = download();
    gate_deliver(CASES_EXPORT_DROP, &drop, sizeof drop);
    CHECK_EQ_U64(test, gate_count(CASES_UPLOAD_REVOKED), 0);
    memset(drop.hash, HASH_SEED, sizeof drop.hash);
    gate_deliver(CASES_EXPORT_DROP, &drop, sizeof drop);
    check_cut(test, conn);
    CHECK_EQ_U64(test, download(), 0);
    check_no(test, 409, CASES_WHY_NO_FILE);
}

static void t_an_owner_no_longer_loses_the_download(ctest_t *test) {
    people_owners_seeded nobody = {0};
    uint64_t conn = 0;
    ready(test);
    conn = download();
    gate_deliver(HOUSE_FOREIGN_PEOPLE_OWNERS_SEEDED, &nobody, sizeof nobody);
    check_cut(test, conn);
    CHECK_EQ_U64(test, download(), 0);
    check_no(test, 404, CASES_WHY_NO_ACCESS);
}

static uint32_t cut_of(uint64_t conn) {
    const cases_media_desk *desk = gate_desk();
    for (uint32_t index = 0; index < CASES_MEDIA_PERMITS; index++) {
        if (desk->permits[index].person == GATE_OWNER && desk->permits[index].conn == conn) return desk->permits[index].cut;
    }
    return UINT32_MAX;
}

static void t_an_export_and_an_original_are_both_cut(ctest_t *test) {
    people_owners_seeded nobody = {0};
    upload_serve original = {0};
    uint32_t media = 0;
    uint64_t view = 0;
    uint64_t exported = 0;
    ready(test);
    media = gate_item(GATE_STAFF);
    CHECK(test, media != 0u && media != GATE_CASE);
    gate_grant(GATE_CASE, GATE_OWNER, CASES_LEVEL_VIEW, 0);
    view = gate_permit(media, GATE_OWNER);
    exported = download();
    gate_ask(UPLOAD_ASK_ORIGINAL, media, gate_emails[GATE_OWNER]);
    CHECK(test, gate_output(CASES_UPLOAD_SERVE, &original, sizeof original));
    CHECK(test, view != 0u && exported != 0u);
    CHECK_EQ_U64(test, cut_of(exported), 0);
    CHECK_EQ_U64(test, cut_of(original.conn), 0);
    gate_deliver(HOUSE_FOREIGN_PEOPLE_OWNERS_SEEDED, &nobody, sizeof nobody);
    CHECK_EQ_U64(test, gate_count(CASES_UPLOAD_REVOKED), 2);
    CHECK_EQ_U64(test, cut_of(exported), 1);
    CHECK_EQ_U64(test, cut_of(original.conn), 1);
    CHECK_EQ_U64(test, cut_of(view), 0);
}

static void t_a_kept_export_has_the_rights_checked_without_a_permit(ctest_t *test) {
    people_removed removed = {.person = GATE_OWNER};
    people_email_set email = {.person = GATE_OWNER};
    CHECK(test, gate_reset());
    gate_deliver(HOUSE_FOREIGN_PEOPLE_EMAIL_SET, &email, sizeof email);
    CHECK_EQ_U64(test, gate_count(CASES_RIGHTS_CHANGED), 0);
    ready(test);
    gate_deliver(HOUSE_FOREIGN_PEOPLE_EMAIL_SET, &email, sizeof email);
    CHECK_EQ_U64(test, gate_count(CASES_RIGHTS_CHANGED), 1);
    ready(test);
    gate_deliver(HOUSE_FOREIGN_PEOPLE_REMOVED, &removed, sizeof removed);
    CHECK_EQ_U64(test, gate_count(CASES_RIGHTS_CHANGED), 1);
}

CTEST_SUITE("cases_gate_export", {"an_owner_gets_the_finished_export", t_an_owner_gets_the_finished_export},
            {"everybody_else_gets_the_one_404_and_the_audit_says_why", t_everybody_else_gets_the_one_404_and_the_audit_says_why},
            {"an_owner_without_a_file_is_told_to_make_it_again", t_an_owner_without_a_file_is_told_to_make_it_again},
            {"the_file_ends_at_the_time_the_tool_named", t_the_file_ends_at_the_time_the_tool_named},
            {"a_dropped_file_ends_its_download_only", t_a_dropped_file_ends_its_download_only},
            {"an_owner_no_longer_loses_the_download", t_an_owner_no_longer_loses_the_download},
            {"an_export_and_an_original_are_both_cut", t_an_export_and_an_original_are_both_cut},
            {"a_kept_export_has_the_rights_checked_without_a_permit", t_a_kept_export_has_the_rights_checked_without_a_permit})
