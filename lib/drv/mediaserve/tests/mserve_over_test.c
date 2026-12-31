#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/mediaserve/tests/porter.h"

enum { TURNS = 12, SMALL = 3000, YOUNG_MS = 300, OLD_MS = 11000 };

static const unsigned char HALF[] = {'G', 'E', 'T', ' ', '/'};

static porter_client *fresh;
static porter_client *waits;

static void turn_shut(void) {
    drv port = mserve_driver(&porter_driver);
    drv_turn turn = {.starts = evhost_starts(&porter_host), .shut = true};
    port.turn(port.self, &turn);
}

static bool one_waits_silent(void) {
    fresh = porter_connect(HALF, 0);
    if (fresh == NULL || !porter_settle(TURNS)) return false;
    return fresh->accepted && !fresh->closed;
}

static bool two_ask_while_shut(void) {
    waits = porter_get("/media/export/3", NULL);
    if (waits == NULL) return false;
    memcpy(fresh->given, waits->given, waits->given_len);
    fresh->given_len = waits->given_len;
    turn_shut();
    return true;
}

static bool may_change(void) {
    drv port = mserve_driver(&porter_driver);
    return port.rests(port.self) && port.calm(port.self);
}

static bool the_next_takes(drv_open left) {
    mserve_config config = porter_driver.config;
    if (!mserve_init(&porter_driver, &config)) return false;
    mserve_take_over(&porter_driver, left);
    return porter_settle(TURNS);
}

static void mserve_over_a_silent_connection_goes_on_with_the_next(ctest_t *test) {
    const mserve *driver = &porter_driver;
    drv_open left;
    CHECK(test, porter_start() && one_waits_silent() && two_ask_while_shut());
    CHECK(test, !waits->accepted);
    CHECK_EQ_U64(test, fresh->taken, 0);
    CHECK(test, may_change());
    left = mserve_still_open(driver);
    CHECK(test, left.fresh != 0);
    CHECK_EQ_U64(test, left.answered, 0);
    CHECK(test, the_next_takes(left));
    CHECK_EQ_U64(test, porter_status(fresh), 200);
    CHECK_EQ_U64(test, porter_status(waits), 200);
}

static void settle_shut(uint32_t rounds) {
    for (uint32_t round = 0; round < rounds; round++) {
        turn_shut();
        (void)porter_run();
    }
}

static bool half_request_ready(void) {
    if (!porter_start() || !one_waits_silent()) return false;
    memcpy(fresh->given, HALF, sizeof HALF);
    fresh->given_len = sizeof HALF;
    return porter_settle(TURNS);
}

static bool holds_open(const mserve *driver) {
    drv port = mserve_driver(&porter_driver);
    return !port.calm(driver) && !port.rests(driver) && mserve_still_open(driver).fresh == 0;
}

static uint64_t media_now(void) {
    const ports_clock_t *clock = &porter_driver.config.mono;
    return clock->ops->now_ms(clock->ctx);
}

static void let_go_after(uint64_t wait_ms) {
    drv port = mserve_driver(&porter_driver);
    porter_wait(wait_ms);
    port.let_go(port.self, media_now());
}

static bool let_go_closes(bool check_answered, bool settle) {
    drv port = mserve_driver(&porter_driver);
    turn_shut();
    if (check_answered && mserve_still_open(&porter_driver).answered != 0) return false;
    if (fresh->closed || port.let_go == NULL) return false;
    let_go_after(OLD_MS);
    if (settle) settle_shut(TURNS);
    return fresh->closed && may_change();
}

static void mserve_over_half_a_request_is_waited_for(ctest_t *test) {
    CHECK(test, half_request_ready() && holds_open(&porter_driver));
    CHECK(test, let_go_closes(false, false));
}

static void mserve_over_an_open_upload_is_waited_for(ctest_t *test) {
    drv port = mserve_driver(&porter_driver);
    uint32_t upload;
    CHECK(test, porter_start());
    CHECK(test, port.calm(port.self));
    upload = porter_loaded(SMALL, 1);
    CHECK(test, porter_settle(TURNS));
    CHECK(test, !port.calm(port.self) && !port.rests(port.self));
    CHECK_EQ_U64(test, porter_status(porter_settle_one(porter_done(upload))), MEDIA_STATUS_OK);
    CHECK(test, porter_settle(TURNS));
    CHECK(test, port.calm(port.self) && port.rests(port.self));
}

static bool a_piece_was_read(void) {
    const porter_client *piece = porter_start() ? porter_settle_one(porter_get("/media/2", "Range: bytes=0-1\r\n")) : NULL;
    return piece != NULL && porter_status(piece) == MEDIA_STATUS_PART && porter_book.asked == 1 && may_change();
}

static uint32_t status_of_the_next_piece(void) {
    return porter_status(porter_settle_one(porter_get("/media/2", "Range: bytes=1048000-1048999\r\n")));
}

static bool the_next_takes_what_is_open(void) {
    return the_next_takes(mserve_still_open(&porter_driver));
}

static void mserve_over_a_player_reads_on_after_one_more_question(ctest_t *test) {
    CHECK(test, a_piece_was_read() && the_next_takes_what_is_open());
    CHECK_EQ_U64(test, status_of_the_next_piece(), MEDIA_STATUS_PART);
    CHECK_EQ_U64(test, porter_book.asked, 2);
    CHECK_EQ_U64(test, status_of_the_next_piece(), MEDIA_STATUS_PART);
    CHECK_EQ_U64(test, porter_book.asked, 2);
}

static void mserve_over_access_withdrawn_after_the_change_holds_at_once(ctest_t *test) {
    CHECK(test, a_piece_was_read() && the_next_takes_what_is_open());
    porter_mind = PORTER_REFUSES_FILE;
    CHECK_EQ_U64(test, status_of_the_next_piece(), MEDIA_STATUS_NOT_FOUND);
}

static void mserve_over_access_withdrawn_before_the_change_is_refused_by_the_next(ctest_t *test) {
    CHECK(test, a_piece_was_read());
    porter_mind = PORTER_REFUSES_FILE;
    CHECK_EQ_U64(test, status_of_the_next_piece(), MEDIA_STATUS_PART);
    CHECK_EQ_U64(test, porter_book.asked, 1);
    CHECK(test, may_change() && the_next_takes_what_is_open());
    CHECK_EQ_U64(test, status_of_the_next_piece(), MEDIA_STATUS_NOT_FOUND);
}

static bool feed_get(porter_client *client, const char *target) {
    mediakit_head spec = mediakit_get(target);
    size_t len = mediakit_build(&spec, client->given, sizeof client->given);
    if (len == 0) return false;
    client->given_len = len;
    client->taken = 0;
    return true;
}

static bool half_upload_ready(void) {
    if (!porter_start()) return false;
    fresh = porter_post("/media/open", "{\"kind\":\"image\",\"scope\":\"case\",\"case\":7,\"bytes\":100}");
    if (fresh == NULL || fresh->more_len <= 2u) return false;
    fresh->more_len = 2u;
    return porter_settle(TURNS) && porter_driver.slots[0].phase == MSERVE_RECEIVING;
}

static void mserve_over_half_an_upload_body_is_waited_for(ctest_t *test) {
    CHECK(test, half_upload_ready() && holds_open(&porter_driver));
    CHECK(test, let_go_closes(false, false) && porter_book.opens == 0);
}

static bool slow_answer_ready(const char *target, const char *extra) {
    if (!porter_start()) return false;
    fresh = porter_get(target, extra);
    if (fresh == NULL) return false;
    fresh->window = 1;
    return porter_settle(TURNS) && porter_driver.slots[0].phase == MSERVE_SENDING && porter_driver.slots[0].blocked;
}

static void mserve_over_a_slow_answer_holds_the_exchange(ctest_t *test) {
    CHECK(test, slow_answer_ready("/media/2", "Range: bytes=0-100\r\n") && holds_open(&porter_driver));
    CHECK(test, let_go_closes(true, true));
}

static bool upload_storing(porter_client **done) {
    uint32_t upload;
    if (!porter_start()) return false;
    upload = porter_loaded(SMALL, 1);
    *done = porter_done(upload);
    if (*done == NULL) return false;
    porter_turn();
    if (!porter_run()) return false;
    return porter_driver.uploads.rows[0].stage == MBOOK_STAGE_STORING;
}

static void mserve_over_an_upload_finishing_while_shut_records_once(ctest_t *test) {
    drv port = mserve_driver(&porter_driver);
    porter_client *done = NULL;
    CHECK(test, upload_storing(&done));
    CHECK(test, !port.rests(port.self) && !done->closed);
    settle_shut(TURNS);
    CHECK(test, porter_status(done) == MEDIA_STATUS_OK && porter_book.recorded == 1 && may_change());
}

static bool fresh_pair(porter_client **other) {
    fresh = porter_connect(HALF, 0);
    *other = porter_connect(HALF, 0);
    return fresh != NULL && *other != NULL && porter_settle(TURNS);
}

static bool mixed_taken_over(porter_client **other) {
    drv_open left;
    if (!porter_start()) return false;
    waits = porter_get("/media/4", NULL);
    if (!porter_settle(TURNS) || porter_status(waits) != MEDIA_STATUS_NOT_FOUND || waits->closed) return false;
    if (!fresh_pair(other)) return false;
    left = mserve_still_open(&porter_driver);
    return left.answered != 0 && left.fresh != 0 && may_change() && the_next_takes(left);
}

static bool mixed_answers_match(porter_client *other) {
    if (porter_status(fresh) != MEDIA_STATUS_OK || !porter_holds(fresh, PORTER_EXPORT, 0, PORTER_EXPORT_BYTES)) return false;
    return porter_status(other) == MEDIA_STATUS_OK && porter_holds(other, PORTER_PHOTO, 0, PORTER_PHOTO_BYTES) && !waits->closed;
}

static void mserve_over_mixed_open_connections_never_mix_answers(ctest_t *test) {
    porter_client *other = NULL;
    CHECK(test, mixed_taken_over(&other));
    CHECK(test, feed_get(fresh, "/media/export/3") && feed_get(other, "/media/1") && porter_settle(TURNS));
    CHECK(test, mixed_answers_match(other));
    waits->gone = true;
    CHECK(test, porter_settle(TURNS) && waits->closed && may_change());
}

static void mserve_over_an_ended_permit_holds_the_exchange(ctest_t *test) {
    drv port = mserve_driver(&porter_driver);
    drv_turn low = {.low_space = true};
    CHECK(test, slow_answer_ready("/media/1", NULL));
    low.starts = evhost_starts(&porter_host);
    fresh->window = PORTER_OUT_BYTES;
    porter_turn_as(&low);
    CHECK(test, !port.calm(port.self) && !port.rests(port.self));
    settle_shut(TURNS);
    CHECK(test, porter_book.sent == 1 && may_change());
}

static void mserve_over_an_unasked_request_stays_unpushed_while_shut(ctest_t *test) {
    drv_turn low = {.accept = true, .low_space = true};
    CHECK(test, porter_start());
    low.starts = evhost_starts(&porter_host);
    fresh = porter_get("/media/2", NULL);
    CHECK(test, fresh != NULL);
    porter_turn_as(&low);
    CHECK(test, porter_driver.slots[0].phase == MSERVE_ASKING && !porter_driver.slots[0].pushed);
    settle_shut(TURNS);
    CHECK(test, !porter_driver.slots[0].pushed && porter_book.asked == 0);
}

static void mserve_over_second_request_after_handover_is_discarded(ctest_t *test) {
    porter_client *other = NULL;
    uint64_t asked;
    size_t out_len;
    CHECK(test, mixed_taken_over(&other));
    asked = porter_book.asked;
    out_len = waits->out_len;
    waits->taken = 0;
    CHECK(test, feed_get(waits, "/media/1") && porter_settle(TURNS));
    CHECK(test, waits->out_len == out_len && porter_book.asked == asked);
}

static bool stage_erased_file(void) {
    uint32_t upload;
    if (!porter_start()) return false;
    upload = porter_loaded(SMALL, 1);
    mediakit_digest(porter_content, SMALL, porter_erased.hash);
    if (porter_status(porter_settle_one(porter_done(upload))) != MEDIA_STATUS_OK || !porter_settle(TURNS)) return false;
    return mediakit_exists(mediakit_hash_name(porter_erased.hash));
}

static void mserve_over_nothing_is_erased_before_let_in(ctest_t *test) {
    mserve_config config;
    drv_turn held = {.shut = true, .indoors = true};
    drv_turn open = {.accept = true};
    CHECK(test, stage_erased_file());
    config = porter_driver.config;
    held.starts = evhost_starts(&porter_host);
    open.starts = held.starts;
    CHECK(test, mserve_init(&porter_driver, &config));
    porter_turn_as(&held);
    CHECK(test, !porter_driver.reap.running && mediakit_exists(mediakit_hash_name(porter_erased.hash)));
    porter_turn_as(&open);
    CHECK(test, porter_settle(TURNS) && !mediakit_exists(mediakit_hash_name(porter_erased.hash)));
}

static unsigned char media_raw[PORTER_HEAD_BYTES];
static size_t media_raw_len;

static bool young_half_ready(size_t *half_len) {
    if (!porter_start()) return false;
    fresh = porter_get("/media/export/3", NULL);
    if (fresh == NULL || fresh->given_len <= 10u || fresh->given_len > sizeof media_raw) return false;
    memcpy(media_raw, fresh->given, fresh->given_len);
    media_raw_len = fresh->given_len;
    *half_len = media_raw_len / 2u;
    fresh->given_len = *half_len;
    return porter_settle(TURNS) && !fresh->closed;
}

static void mserve_over_a_young_half_request_finishes(ctest_t *test) {
    size_t half_len = 0;
    CHECK(test, young_half_ready(&half_len));
    turn_shut();
    let_go_after(YOUNG_MS);
    CHECK(test, !fresh->closed);
    memcpy(fresh->given, media_raw, media_raw_len);
    fresh->given_len = media_raw_len;
    CHECK(test, porter_settle(TURNS) && porter_status(fresh) == MEDIA_STATUS_OK);
}

static void mserve_over_an_old_half_request_is_closed(ctest_t *test) {
    size_t half_len = 0;
    CHECK(test, young_half_ready(&half_len));
    turn_shut();
    let_go_after(OLD_MS);
    CHECK(test, fresh->closed && may_change());
}

static void mserve_over_a_young_blocked_answer_finishes(ctest_t *test) {
    CHECK(test, slow_answer_ready("/media/2", "Range: bytes=0-100\r\n"));
    turn_shut();
    let_go_after(YOUNG_MS);
    CHECK(test, !fresh->closed);
    fresh->window = PORTER_OUT_BYTES;
    CHECK(test, porter_settle(TURNS) && porter_status(fresh) == MEDIA_STATUS_PART);
}

static void mserve_over_an_old_blocked_answer_is_closed(ctest_t *test) {
    CHECK(test, slow_answer_ready("/media/2", "Range: bytes=0-100\r\n"));
    turn_shut();
    let_go_after(OLD_MS);
    settle_shut(TURNS);
    CHECK(test, fresh->closed && may_change());
}

CTEST_SUITE("mserve_over", {"a_silent_connection_goes_on_with_the_next", mserve_over_a_silent_connection_goes_on_with_the_next},
            {"half_a_request_is_waited_for", mserve_over_half_a_request_is_waited_for},
            {"an_open_upload_is_waited_for", mserve_over_an_open_upload_is_waited_for},
            {"a_player_reads_on_after_one_more_question", mserve_over_a_player_reads_on_after_one_more_question},
            {"access_withdrawn_after_the_change_holds_at_once", mserve_over_access_withdrawn_after_the_change_holds_at_once},
            {"access_withdrawn_before_the_change_is_refused_by_the_next", mserve_over_access_withdrawn_before_the_change_is_refused_by_the_next},
            {"half_an_upload_body_is_waited_for", mserve_over_half_an_upload_body_is_waited_for},
            {"a_slow_answer_holds_the_exchange", mserve_over_a_slow_answer_holds_the_exchange},
            {"an_upload_finishing_while_shut_records_once", mserve_over_an_upload_finishing_while_shut_records_once},
            {"mixed_open_connections_never_mix_answers", mserve_over_mixed_open_connections_never_mix_answers},
            {"an_ended_permit_holds_the_exchange", mserve_over_an_ended_permit_holds_the_exchange},
            {"an_unasked_request_stays_unpushed_while_shut", mserve_over_an_unasked_request_stays_unpushed_while_shut},
            {"second_request_after_handover_is_discarded", mserve_over_second_request_after_handover_is_discarded},
            {"nothing_is_erased_before_let_in", mserve_over_nothing_is_erased_before_let_in},
            {"a_young_half_request_finishes", mserve_over_a_young_half_request_finishes},
            {"an_old_half_request_is_closed", mserve_over_an_old_half_request_is_closed},
            {"a_young_blocked_answer_finishes", mserve_over_a_young_blocked_answer_finishes},
            {"an_old_blocked_answer_is_closed", mserve_over_an_old_blocked_answer_is_closed})
