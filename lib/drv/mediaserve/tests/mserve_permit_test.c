#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/drv/mediaserve/tests/porter.h"

enum { SMALL_WINDOW = 4096, SLICE = 1000 };

static void t_ranges_use_the_first_permit_without_another_event(ctest_t *test) {
    porter_client *probe;
    porter_client *middle;
    porter_client *last;
    CHECK(test, porter_start());
    probe = porter_get("/media/2", "Range: bytes=0-1\r\n");
    CHECK(test, porter_settle(3));
    middle = porter_get("/media/2", "Range: bytes=1048000-1048999\r\n");
    last = porter_get("/media/2", "Range: bytes=-100\r\n");
    CHECK(test, porter_settle(4));
    CHECK(test, porter_says(probe, "HTTP/1.1 206 Partial Content\r\n"));
    CHECK(test, porter_says(probe, "Content-Range: bytes 0-1/2097252\r\n"));
    CHECK(test, porter_holds(probe, PORTER_VIDEO, 0, 2));
    CHECK(test, porter_holds(middle, PORTER_VIDEO, 1048000, SLICE));
    CHECK(test, porter_holds(last, PORTER_VIDEO, PORTER_VIDEO_BYTES - 100, 100));
    CHECK_EQ_U64(test, porter_book.asked, 1);
    CHECK_EQ_U64(test, porter_book.sent, 0);
    porter_wait(MBOOK_PERMIT_MS);
    CHECK(test, porter_settle(2));
    CHECK_EQ_U64(test, porter_book.sent, 1);
    CHECK_EQ_U64(test, porter_book.sent_bytes, 2 + SLICE + 100);
    CHECK_EQ_U64(test, porter_book.last_outcome, UPLOAD_SENT_CUT);
}

static void t_a_range_past_the_end_names_the_length(ctest_t *test) {
    porter_client *client;
    CHECK(test, porter_start());
    client = porter_get("/media/1", "Range: bytes=3000-\r\n");
    CHECK(test, porter_settle(4));
    CHECK(test, porter_says(client, "HTTP/1.1 416 Range Not Satisfiable\r\n"));
    CHECK(test, porter_says(client, "Content-Range: bytes */3000\r\n"));
}

static void t_the_house_is_asked_again_after_ten_minutes(ctest_t *test) {
    CHECK(test, porter_start());
    CHECK(test, porter_get("/media/2", "Range: bytes=0-1\r\n") != NULL);
    CHECK(test, porter_settle(3));
    porter_wait(MBOOK_PERMIT_MS);
    CHECK(test, porter_get("/media/2", "Range: bytes=0-1\r\n") != NULL);
    CHECK(test, porter_settle(3));
    CHECK_EQ_U64(test, porter_book.asked, 2);
}

static void t_a_whole_answer_uses_the_permit_up(ctest_t *test) {
    CHECK(test, porter_start());
    CHECK(test, porter_get("/media/1", NULL) != NULL);
    CHECK(test, porter_settle(4));
    CHECK(test, porter_get("/media/1", NULL) != NULL);
    CHECK(test, porter_settle(4));
    CHECK_EQ_U64(test, porter_book.asked, 2);
    CHECK_EQ_U64(test, porter_book.sent, 2);
}

static void t_a_revoke_cuts_the_running_answer(ctest_t *test) {
    porter_client *client;
    size_t before;
    CHECK(test, porter_start());
    client = porter_get("/media/2", NULL);
    client->window = SMALL_WINDOW;
    CHECK(test, porter_settle(4));
    before = client->out_len;
    CHECK_EQ_U64(test, before, SMALL_WINDOW);
    CHECK(test, porter_rule_push(porter_book.last_conn));
    CHECK(test, porter_run());
    client->window = PORTER_OUT_BYTES;
    CHECK(test, porter_settle(3));
    CHECK_EQ_U64(test, client->out_len, before);
    CHECK(test, client->closed);
    CHECK_EQ_U64(test, porter_book.sent, 1);
    CHECK_EQ_U64(test, porter_book.last_outcome, UPLOAD_SENT_CUT);
    client = porter_get("/media/2", "Range: bytes=0-1\r\n");
    CHECK(test, porter_settle(3));
    CHECK_EQ_U64(test, porter_book.asked, 2);
}

static void t_a_permit_nobody_used_ends_after_ten_seconds(ctest_t *test) {
    porter_client *client;
    CHECK(test, porter_start());
    client = porter_get("/media/1", NULL);
    porter_turn();
    client->gone = true;
    porter_turn();
    CHECK(test, client->closed);
    CHECK(test, porter_settle(2));
    CHECK_EQ_U64(test, porter_book.sent, 0);
    porter_wait(MBOOK_UNUSED_MS);
    CHECK(test, porter_settle(2));
    CHECK_EQ_U64(test, porter_book.sent, 1);
    CHECK_EQ_U64(test, porter_book.sent_bytes, 0);
}

static void t_a_look_first_and_the_picture_are_one_opening(ctest_t *test) {
    CHECK(test, porter_start());
    CHECK(test, porter_get("/media/1", "Range: bytes=0-0\r\n") != NULL);
    CHECK(test, porter_settle(3));
    CHECK(test, porter_get("/media/1", NULL) != NULL);
    CHECK(test, porter_settle(4));
    CHECK_EQ_U64(test, porter_book.asked, 1);
    CHECK_EQ_U64(test, porter_book.sent, 1);
    CHECK(test, porter_get("/media/1", "Range: bytes=0-0\r\n") != NULL);
    CHECK(test, porter_settle(3));
    CHECK_EQ_U64(test, porter_book.asked, 2);
}

static void t_every_export_request_asks_the_house(ctest_t *test) {
    porter_client *first;
    porter_client *second;
    CHECK(test, porter_start());
    first = porter_get("/media/export/3", NULL);
    second = porter_get("/media/export/3", NULL);
    CHECK(test, porter_settle(6));
    CHECK(test, porter_holds(first, PORTER_EXPORT, 0, PORTER_EXPORT_BYTES));
    CHECK(test, porter_holds(second, PORTER_EXPORT, 0, PORTER_EXPORT_BYTES));
    CHECK_EQ_U64(test, porter_book.exports, 2);
    CHECK_EQ_U64(test, porter_book.sent, 2);
}

static void t_an_original_and_a_view_never_share_a_permit(ctest_t *test) {
    porter_client *view;
    porter_client *original;
    CHECK(test, porter_start());
    view = porter_get("/media/2", "Range: bytes=0-1\r\n");
    CHECK(test, porter_settle(3));
    original = porter_get("/media/2/original", NULL);
    original->window = SMALL_WINDOW;
    CHECK(test, porter_settle(3));
    CHECK_EQ_U64(test, porter_book.asked, 2);
    CHECK_EQ_U64(test, porter_book.last_route, UPLOAD_ASK_ORIGINAL);
    CHECK(test, porter_says(view, "Content-Disposition: inline; filename=\"media-2.mp4\"\r\n"));
    porter_wait(MBOOK_UNUSED_MS);
    CHECK(test, porter_get("/media/2/original", NULL) != NULL);
    CHECK(test, porter_settle(3));
    CHECK_EQ_U64(test, porter_book.asked, 3);
}

static void t_a_view_beside_a_running_original_asks_the_house(ctest_t *test) {
    porter_client *original;
    porter_client *view;
    CHECK(test, porter_start());
    original = porter_get("/media/2/original", NULL);
    original->window = SMALL_WINDOW;
    CHECK(test, porter_settle(3));
    view = porter_get("/media/2", "Range: bytes=0-1\r\n");
    CHECK(test, porter_settle(3));
    CHECK_EQ_U64(test, porter_book.asked, 2);
    CHECK_EQ_U64(test, porter_book.last_route, UPLOAD_ASK_GET);
    CHECK(test, porter_says(view, "HTTP/1.1 206 Partial Content\r\n"));
}

static void t_an_original_nobody_waits_for_serves_no_view(ctest_t *test) {
    porter_client *client;
    CHECK(test, porter_start());
    client = porter_get("/media/1/original", NULL);
    porter_turn();
    client->gone = true;
    porter_turn();
    CHECK(test, client->closed);
    CHECK(test, porter_settle(2));
    CHECK(test, porter_get("/media/1", NULL) != NULL);
    CHECK(test, porter_settle(4));
    CHECK_EQ_U64(test, porter_book.asked, 2);
}

static void t_a_conflict_the_house_names_reaches_the_client(ctest_t *test) {
    porter_client *client;
    CHECK(test, porter_start());
    client = porter_get("/media/export/7", NULL);
    CHECK(test, porter_settle(4));
    CHECK(test, porter_says(client, "HTTP/1.1 409 Conflict\r\n"));
    CHECK_EQ_U64(test, porter_body(client, NULL), client->out_len);
}

static void t_a_restart_forgets_the_permits(ctest_t *test) {
    CHECK(test, porter_start());
    CHECK(test, porter_get("/media/2", "Range: bytes=0-1\r\n") != NULL);
    CHECK(test, porter_settle(3));
    CHECK(test, porter_restart());
    CHECK(test, porter_get("/media/2", "Range: bytes=0-1\r\n") != NULL);
    CHECK(test, porter_settle(3));
    CHECK_EQ_U64(test, porter_book.asked, 2);
}

CTEST_SUITE("mserve_permit",
            {"ranges_use_the_first_permit_without_another_event", t_ranges_use_the_first_permit_without_another_event},
            {"a_range_past_the_end_names_the_length", t_a_range_past_the_end_names_the_length},
            {"the_house_is_asked_again_after_ten_minutes", t_the_house_is_asked_again_after_ten_minutes},
            {"a_whole_answer_uses_the_permit_up", t_a_whole_answer_uses_the_permit_up},
            {"a_revoke_cuts_the_running_answer", t_a_revoke_cuts_the_running_answer},
            {"a_permit_nobody_used_ends_after_ten_seconds", t_a_permit_nobody_used_ends_after_ten_seconds},
            {"a_look_first_and_the_picture_are_one_opening", t_a_look_first_and_the_picture_are_one_opening},
            {"every_export_request_asks_the_house", t_every_export_request_asks_the_house},
            {"an_original_and_a_view_never_share_a_permit", t_an_original_and_a_view_never_share_a_permit},
            {"a_view_beside_a_running_original_asks_the_house", t_a_view_beside_a_running_original_asks_the_house},
            {"an_original_nobody_waits_for_serves_no_view", t_an_original_nobody_waits_for_serves_no_view},
            {"a_conflict_the_house_names_reaches_the_client", t_a_conflict_the_house_names_reaches_the_client},
            {"a_restart_forgets_the_permits", t_a_restart_forgets_the_permits})
