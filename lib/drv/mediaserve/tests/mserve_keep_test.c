#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/mediaserve/tests/porter.h"

enum { SMALL = 3000, BIG = 2 * UPLOAD_PART_BYTES + 100, TURNS = 12, HOUR_MS = 3600000 };

static uint32_t status_after(porter_client *client) {
    return porter_status(porter_settle_one(client));
}

static bool table_empty(void) {
    for (uint32_t row = 0; row < MBOOK_UPLOADS; row++) {
        if (porter_driver.uploads.rows[row].stage != MBOOK_STAGE_FREE) return false;
    }
    return true;
}

static upload_hash hash_of(size_t len) {
    upload_hash hash;
    mediakit_digest(porter_content, len, hash.hash);
    return hash;
}

static void check_gone(ctest_t *test, const mediakit_census *before) {
    CHECK(test, porter_settle(TURNS));
    CHECK(test, table_empty());
    CHECK_EQ_U64(test, mediakit_count().finals, before->finals);
    CHECK_EQ_U64(test, mediakit_count().stagings, 0);
    CHECK_EQ_U64(test, mediakit_store.used.files, before->finals);
}

static void t_a_refused_question_keeps_nothing(ctest_t *test) {
    mediakit_census before;
    uint32_t upload;
    CHECK(test, porter_start());
    before = mediakit_count();
    porter_mind = PORTER_REFUSES_OPEN;
    CHECK_EQ_U64(test, porter_status(porter_open(SMALL)), MEDIA_STATUS_TOO_LARGE);
    CHECK(test, table_empty());
    porter_mind = PORTER_REFUSES_DONE;
    upload = porter_loaded(SMALL, 1);
    CHECK_EQ_U64(test, mediakit_count().stagings, 1);
    CHECK_EQ_U64(test, status_after(porter_done(upload)), MEDIA_STATUS_NOT_FOUND);
    CHECK_EQ_U64(test, porter_book.finished, 0);
    check_gone(test, &before);
}

static void t_a_refused_record_takes_its_files_away_again(ctest_t *test) {
    mediakit_census before;
    uint32_t upload;
    CHECK(test, porter_start());
    before = mediakit_count();
    porter_mind = PORTER_REFUSES_RECORD;
    upload = porter_loaded(BIG, 1);
    CHECK_EQ_U64(test, status_after(porter_done(upload)), MEDIA_STATUS_CONFLICT);
    CHECK_EQ_U64(test, porter_book.finished_outcome, UPLOAD_PUT_OK);
    check_gone(test, &before);
}

static void t_a_refused_record_leaves_files_that_were_there_before(ctest_t *test) {
    mediakit_census before;
    uint32_t first;
    uint32_t second;
    CHECK(test, porter_start());
    first = porter_loaded(SMALL, 1);
    CHECK_EQ_U64(test, status_after(porter_done(first)), MEDIA_STATUS_OK);
    before = mediakit_count();
    porter_mind = PORTER_REFUSES_RECORD;
    second = porter_loaded(SMALL, 1);
    CHECK_EQ_U64(test, status_after(porter_done(second)), MEDIA_STATUS_CONFLICT);
    check_gone(test, &before);
}

static void t_a_refused_record_leaves_files_an_item_uses_by_now(ctest_t *test) {
    uint32_t upload;
    uint32_t finals;
    CHECK(test, porter_start());
    finals = mediakit_count().finals;
    porter_mind = PORTER_REFUSES_RECORD;
    upload = porter_loaded(SMALL, 1);
    porter_used = hash_of(SMALL);
    CHECK_EQ_U64(test, status_after(porter_done(upload)), MEDIA_STATUS_CONFLICT);
    CHECK_EQ_U64(test, mediakit_count().finals, finals + 1);
    CHECK(test, table_empty());
}

static void t_a_question_in_a_broken_step_can_be_asked_again(ctest_t *test) {
    uint32_t upload;
    CHECK(test, porter_start());
    porter_mind = PORTER_BREAKS_OPEN;
    CHECK_EQ_U64(test, porter_status(porter_open(SMALL)), MEDIA_STATUS_TRY_AGAIN);
    CHECK(test, table_empty());
    porter_mind = PORTER_BREAKS_DONE;
    upload = porter_loaded(SMALL, 1);
    CHECK_EQ_U64(test, status_after(porter_done(upload)), MEDIA_STATUS_TRY_AGAIN);
    porter_mind = PORTER_AGREES;
    CHECK_EQ_U64(test, status_after(porter_done(upload)), MEDIA_STATUS_OK);
    CHECK_EQ_U64(test, porter_book.recorded, 1);
}

static void t_a_record_in_a_broken_step_is_tried_three_times(ctest_t *test) {
    mediakit_census before;
    uint32_t upload;
    CHECK(test, porter_start());
    before = mediakit_count();
    porter_mind = PORTER_BREAKS_RECORD;
    upload = porter_loaded(SMALL, 1);
    CHECK_EQ_U64(test, status_after(porter_done(upload)), MEDIA_STATUS_INTERNAL);
    CHECK_EQ_U64(test, porter_book.recorded, 0);
    check_gone(test, &before);
}

static void t_a_client_that_left_before_the_answer_ends_its_upload(ctest_t *test) {
    mediakit_census before;
    porter_client *client;
    CHECK(test, porter_start());
    before = mediakit_count();
    client = porter_post("/media/open", "{\"kind\":\"image\",\"scope\":\"case\",\"case\":7,\"bytes\":3000}");
    CHECK(test, client != NULL);
    if (client == NULL) return;
    porter_turn();
    client->gone = true;
    porter_turn();
    CHECK(test, porter_settle(TURNS));
    CHECK_EQ_U64(test, porter_book.opens, 1);
    CHECK_EQ_U64(test, porter_book.finished, 1);
    CHECK_EQ_U64(test, porter_book.finished_outcome, UPLOAD_PUT_CUT);
    check_gone(test, &before);
}

static void t_a_client_that_left_during_done_still_gets_its_item(ctest_t *test) {
    uint32_t upload;
    porter_client *client;
    CHECK(test, porter_start());
    upload = porter_loaded(BIG, 1);
    client = porter_done(upload);
    CHECK(test, client != NULL);
    if (client == NULL) return;
    CHECK(test, porter_settle(1));
    client->gone = true;
    CHECK(test, porter_settle(TURNS));
    CHECK_EQ_U64(test, porter_book.recorded, 1);
    CHECK_EQ_U64(test, client->out_len, 0);
    CHECK(test, table_empty());
}

static void t_an_upload_left_for_an_hour_is_cut(ctest_t *test) {
    mediakit_census before;
    CHECK(test, porter_start());
    before = mediakit_count();
    CHECK(test, porter_loaded(SMALL, 1) != 0);
    porter_wait(HOUR_MS);
    CHECK(test, porter_settle(TURNS));
    CHECK_EQ_U64(test, porter_book.finished, 1);
    CHECK_EQ_U64(test, porter_book.finished_outcome, UPLOAD_PUT_CUT);
    CHECK_EQ_U64(test, porter_book.finished_parts, 0);
    check_gone(test, &before);
}

static void t_a_full_store_is_reported_at_the_opening(ctest_t *test) {
    CHECK(test, porter_start());
    mediakit_store.config.cap_bytes = mediakit_store.used.bytes + SMALL;
    CHECK_EQ_U64(test, porter_status(porter_open(SMALL + 1)), MEDIA_STATUS_CONFLICT);
    CHECK_EQ_U64(test, porter_book.finished_outcome, UPLOAD_PUT_FULL);
    CHECK_EQ_U64(test, porter_status(porter_open(SMALL)), MEDIA_STATUS_OK);
}

static void t_a_restart_drops_what_was_not_recorded(ctest_t *test) {
    mediakit_census before;
    uint32_t upload;
    CHECK(test, porter_start());
    before = mediakit_count();
    upload = porter_loaded(BIG, 1);
    CHECK_EQ_U64(test, mediakit_count().stagings, 3);
    CHECK(test, porter_restart());
    check_gone(test, &before);
    CHECK_EQ_U64(test, status_after(porter_done(upload)), MEDIA_STATUS_NOT_FOUND);
}

CTEST_SUITE("mserve_keep", {"a_refused_question_keeps_nothing", t_a_refused_question_keeps_nothing},
            {"a_refused_record_takes_its_files_away_again", t_a_refused_record_takes_its_files_away_again},
            {"a_refused_record_leaves_files_that_were_there_before", t_a_refused_record_leaves_files_that_were_there_before},
            {"a_refused_record_leaves_files_an_item_uses_by_now", t_a_refused_record_leaves_files_an_item_uses_by_now},
            {"a_question_in_a_broken_step_can_be_asked_again", t_a_question_in_a_broken_step_can_be_asked_again},
            {"a_record_in_a_broken_step_is_tried_three_times", t_a_record_in_a_broken_step_is_tried_three_times},
            {"a_client_that_left_before_the_answer_ends_its_upload", t_a_client_that_left_before_the_answer_ends_its_upload},
            {"a_client_that_left_during_done_still_gets_its_item", t_a_client_that_left_during_done_still_gets_its_item},
            {"an_upload_left_for_an_hour_is_cut", t_an_upload_left_for_an_hour_is_cut},
            {"a_full_store_is_reported_at_the_opening", t_a_full_store_is_reported_at_the_opening},
            {"a_restart_drops_what_was_not_recorded", t_a_restart_drops_what_was_not_recorded})
