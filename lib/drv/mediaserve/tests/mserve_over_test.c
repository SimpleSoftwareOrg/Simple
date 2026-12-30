#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/mediaserve/tests/porter.h"

enum { TURNS = 12, SMALL = 3000, SMALL_WINDOW = 300 };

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
    return port.rests(port.self) && port.calm(port.self, DRV_WAITS);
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
    CHECK(test, port.calm(driver, DRV_WAITS));
    memcpy(fresh->given, HALF, sizeof HALF);
    fresh->given_len = sizeof HALF;
    CHECK(test, porter_settle(TURNS));
    CHECK(test, !port.calm(driver, DRV_WAITS) && !port.rests(driver));
    CHECK_EQ_U64(test, mserve_still_open(driver).fresh, 0);
    turn_shut();
    CHECK(test, !fresh->closed);
}

static void mserve_over_an_open_upload_is_waited_for(ctest_t *test) {
    drv port = mserve_driver(&porter_driver);
    uint32_t upload;
    CHECK(test, porter_start());
    CHECK(test, port.calm(port.self, DRV_WAITS));
    upload = porter_loaded(SMALL, 1);
    CHECK(test, porter_settle(TURNS));
    CHECK(test, !port.calm(port.self, DRV_WAITS) && !port.rests(port.self));
    CHECK_EQ_U64(test, porter_status(porter_settle_one(porter_done(upload))), MEDIA_STATUS_OK);
    CHECK(test, porter_settle(TURNS));
    CHECK(test, port.calm(port.self, DRV_WAITS) && port.rests(port.self));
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

static porter_client *read_slowly(const char *address) {
    porter_client *client = porter_get(address, NULL);
    if (client == NULL) return NULL;
    client->window = SMALL_WINDOW;
    return porter_settle_one(client);
}

static bool holds_until(drv_patience patience) {
    drv port = mserve_driver(&porter_driver);
    return !port.calm(port.self, patience - 1u) && port.calm(port.self, patience);
}

static bool goes_at(const porter_client *client, drv_patience patience) {
    drv port = mserve_driver(&porter_driver);
    port.let_go(port.self, patience - 1u);
    if (client->closed) return false;
    port.let_go(port.self, patience);
    return client->closed && porter_settle(TURNS) && may_change();
}

static void mserve_over_half_a_request_is_closed_when_nobody_waits_for_it(ctest_t *test) {
    CHECK(test, porter_start() && one_waits_silent());
    memcpy(fresh->given, HALF, sizeof HALF);
    fresh->given_len = sizeof HALF;
    CHECK(test, porter_settle(TURNS) && holds_until(DRV_WAITS_FOR_NO_REQUEST) && goes_at(fresh, DRV_WAITS_FOR_NO_REQUEST));
}

static void mserve_over_a_slow_player_goes_on_with_a_piece(ctest_t *test) {
    const porter_client *slow = porter_start() ? read_slowly("/media/2") : NULL;
    CHECK(test, slow != NULL && porter_status(slow) == MEDIA_STATUS_OK);
    CHECK(test, holds_until(DRV_WAITS_FOR_NO_ANSWER) && goes_at(slow, DRV_WAITS_FOR_NO_ANSWER));
    CHECK(test, the_next_takes_what_is_open());
    CHECK_EQ_U64(test, status_of_the_next_piece(), MEDIA_STATUS_PART);
}

static void mserve_over_an_export_has_no_pieces_and_is_waited_for(ctest_t *test) {
    const porter_client *slow = porter_start() ? read_slowly("/media/export/3") : NULL;
    CHECK(test, slow != NULL && holds_until(DRV_WAITS_FOR_NO_UPLOAD) && goes_at(slow, DRV_WAITS_FOR_NO_UPLOAD));
}

static void mserve_over_an_open_upload_ends_when_nobody_waits_for_it(ctest_t *test) {
    drv port = mserve_driver(&porter_driver);
    uint32_t upload;
    CHECK(test, porter_start());
    upload = porter_loaded(SMALL, 1);
    CHECK(test, porter_settle(TURNS) && holds_until(DRV_WAITS_FOR_NO_UPLOAD));
    port.let_go(port.self, DRV_WAITS_FOR_NO_ANSWER);
    CHECK(test, porter_settle(TURNS) && !may_change());
    port.let_go(port.self, DRV_WAITS_FOR_NO_UPLOAD);
    CHECK(test, porter_settle(TURNS) && may_change() && porter_book.finished_outcome == UPLOAD_PUT_CUT);
    CHECK_EQ_U64(test, porter_status(porter_settle_one(porter_done(upload))), MEDIA_STATUS_NOT_FOUND);
}

CTEST_SUITE("mserve_over", {"a_silent_connection_goes_on_with_the_next", mserve_over_a_silent_connection_goes_on_with_the_next},
            {"half_a_request_is_closed_when_nobody_waits_for_it", mserve_over_half_a_request_is_closed_when_nobody_waits_for_it},
            {"a_slow_player_goes_on_with_a_piece", mserve_over_a_slow_player_goes_on_with_a_piece},
            {"an_export_has_no_pieces_and_is_waited_for", mserve_over_an_export_has_no_pieces_and_is_waited_for},
            {"an_open_upload_ends_when_nobody_waits_for_it", mserve_over_an_open_upload_ends_when_nobody_waits_for_it},
            {"half_a_request_is_waited_for", mserve_over_half_a_request_is_waited_for},
            {"an_open_upload_is_waited_for", mserve_over_an_open_upload_is_waited_for},
            {"a_player_reads_on_after_one_more_question", mserve_over_a_player_reads_on_after_one_more_question},
            {"access_withdrawn_after_the_change_holds_at_once", mserve_over_access_withdrawn_after_the_change_holds_at_once},
            {"access_withdrawn_before_the_change_is_refused_by_the_next", mserve_over_access_withdrawn_before_the_change_is_refused_by_the_next})
