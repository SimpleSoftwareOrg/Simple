#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/mediaserve/tests/porter.h"

enum { TURNS = 12, SMALL = 3000 };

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

static void mserve_over_half_a_request_is_waited_for(ctest_t *test) {
    const mserve *driver = &porter_driver;
    drv port = mserve_driver(&porter_driver);
    CHECK(test, porter_start() && one_waits_silent());
    CHECK(test, port.calm(driver));
    memcpy(fresh->given, HALF, sizeof HALF);
    fresh->given_len = sizeof HALF;
    CHECK(test, porter_settle(TURNS));
    CHECK(test, !port.calm(driver) && !port.rests(driver));
    CHECK_EQ_U64(test, mserve_still_open(driver).fresh, 0);
    turn_shut();
    CHECK(test, !fresh->closed);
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
    porter_client *built = porter_get(target, NULL);
    if (built == NULL || built->given_len > sizeof client->given) return false;
    memcpy(client->given, built->given, built->given_len);
    client->given_len = built->given_len;
    return true;
}

static void mserve_over_half_an_upload_body_is_waited_for(ctest_t *test) {
    const mserve *driver = &porter_driver;
    drv port = mserve_driver(&porter_driver);
    size_t rest;
    CHECK(test, porter_start());
    fresh = porter_post("/media/open", "{\"kind\":\"image\",\"scope\":\"case\",\"case\":7,\"bytes\":100}");
    CHECK(test, fresh != NULL && fresh->more_len > 2u);
    rest = fresh->more_len - 2u;
    fresh->more_len = 2u;
    CHECK(test, porter_settle(TURNS) && driver->slots[0].phase == MSERVE_RECEIVING);
    CHECK(test, !port.calm(driver) && !port.rests(driver) && mserve_still_open(driver).fresh == 0);
    turn_shut();
    CHECK(test, !fresh->closed);
    fresh->more_len = rest;
    CHECK(test, porter_settle(TURNS) && porter_status(fresh) == MEDIA_STATUS_OK && porter_book.opens == 1);
    CHECK(test, fresh->closed && !port.calm(driver) && !port.rests(driver));
}

static void mserve_over_a_slow_answer_holds_the_exchange(ctest_t *test) {
    const mserve *driver = &porter_driver;
    drv port = mserve_driver(&porter_driver);
    CHECK(test, porter_start());
    fresh = porter_get("/media/2", "Range: bytes=0-100\r\n");
    CHECK(test, fresh != NULL);
    fresh->window = 1;
    CHECK(test, porter_settle(TURNS) && driver->slots[0].phase == MSERVE_SENDING && driver->slots[0].blocked);
    CHECK(test, !port.calm(driver) && !port.rests(driver) && mserve_still_open(driver).fresh == 0);
    turn_shut();
    CHECK(test, !fresh->closed && mserve_still_open(driver).answered == 0);
    fresh->window = PORTER_OUT_BYTES;
    CHECK(test, porter_settle(TURNS) && porter_status(fresh) == MEDIA_STATUS_PART);
    CHECK(test, porter_holds(fresh, PORTER_VIDEO, 0, 101) && porter_book.asked == 1 && may_change());
}

static void mserve_over_an_upload_finishing_while_shut_records_once(ctest_t *test) {
    drv port = mserve_driver(&porter_driver);
    uint32_t upload;
    porter_client *done;
    CHECK(test, porter_start());
    upload = porter_loaded(SMALL, 1);
    done = porter_done(upload);
    CHECK(test, done != NULL);
    turn_shut();
    CHECK(test, !port.rests(port.self) && !done->closed);
    CHECK(test, porter_settle(TURNS) && porter_status(done) == MEDIA_STATUS_OK);
    CHECK(test, porter_book.recorded == 1 && may_change());
}

static void mserve_over_mixed_open_connections_never_mix_answers(ctest_t *test) {
    porter_client *other;
    drv_open left;
    CHECK(test, porter_start());
    waits = porter_get("/media/4", NULL);
    CHECK(test, porter_settle(TURNS) && porter_status(waits) == MEDIA_STATUS_NOT_FOUND && !waits->closed);
    fresh = porter_connect(HALF, 0);
    other = porter_connect(HALF, 0);
    CHECK(test, fresh != NULL && other != NULL && porter_settle(TURNS));
    left = mserve_still_open(&porter_driver);
    CHECK(test, left.answered != 0 && left.fresh != 0 && may_change() && the_next_takes(left));
    CHECK(test, feed_get(fresh, "/media/export/3") && feed_get(other, "/media/1") && porter_settle(TURNS));
    CHECK(test, porter_status(fresh) == MEDIA_STATUS_OK && porter_holds(fresh, PORTER_EXPORT, 0, PORTER_EXPORT_BYTES));
    CHECK(test, porter_status(other) == MEDIA_STATUS_OK && porter_holds(other, PORTER_PHOTO, 0, PORTER_PHOTO_BYTES) && !waits->closed);
    waits->gone = true;
    CHECK(test, porter_settle(TURNS) && waits->closed && may_change());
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
            {"mixed_open_connections_never_mix_answers", mserve_over_mixed_open_connections_never_mix_answers})
