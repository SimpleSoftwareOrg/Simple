#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/mediaserve/tests/porter.h"

static void t_a_photo_is_served_after_the_house_says_yes(ctest_t *test) {
    porter_client *client;
    CHECK(test, porter_start());
    client = porter_get("/media/1", NULL);
    CHECK(test, porter_settle(4));
    CHECK(test, porter_says(client, "HTTP/1.1 200 OK\r\n"));
    CHECK(test, porter_says(client, "Content-Type: image/jpeg\r\n"));
    CHECK(test, porter_says(client, "Content-Disposition: inline; filename=\"media-1.jpg\"\r\n"));
    CHECK(test, porter_says(client, "Cross-Origin-Resource-Policy: same-origin\r\n"));
    CHECK(test, porter_says(client, "Cache-Control: private, no-store\r\n"));
    CHECK(test, porter_holds(client, PORTER_PHOTO, 0, PORTER_PHOTO_BYTES));
    CHECK(test, client->closed);
    CHECK_EQ_U64(test, porter_book.asked, 1);
    CHECK_EQ_U64(test, porter_book.email_bytes, sizeof "ana@example.com" - 1u);
    CHECK_EQ_U64(test, porter_book.sent, 1);
    CHECK_EQ_U64(test, porter_book.sent_bytes, PORTER_PHOTO_BYTES);
    CHECK_EQ_U64(test, porter_book.last_outcome, UPLOAD_SENT_WHOLE);
}

static void t_a_file_of_three_parts_arrives_whole(ctest_t *test) {
    porter_client *client;
    CHECK(test, porter_start());
    client = porter_get("/media/2", NULL);
    CHECK(test, porter_settle(8));
    CHECK(test, porter_holds(client, PORTER_VIDEO, 0, PORTER_VIDEO_BYTES));
    CHECK_EQ_U64(test, porter_book.sent_bytes, PORTER_VIDEO_BYTES);
}

static void t_an_iphone_video_is_served_as_one(ctest_t *test) {
    porter_client *client;
    CHECK(test, porter_start());
    porter_items[1].type = UPLOAD_TYPE_QUICKTIME;
    client = porter_get("/media/2", "Range: bytes=0-99\r\n");
    CHECK(test, porter_settle(8));
    CHECK(test, porter_says(client, "HTTP/1.1 206 Partial Content\r\n"));
    CHECK(test, porter_says(client, "Content-Type: video/quicktime\r\n"));
    CHECK(test, porter_holds(client, PORTER_VIDEO, 0, 100));
}

static void t_an_export_comes_from_its_own_store_and_whole(ctest_t *test) {
    porter_client *client;
    CHECK(test, porter_start());
    client = porter_get("/media/export/3", "Range: bytes=0-9\r\n");
    CHECK(test, porter_settle(4));
    CHECK(test, porter_says(client, "HTTP/1.1 200 OK\r\n"));
    CHECK(test, porter_says(client, "Content-Disposition: attachment; filename=\"export-3.txt\"\r\n"));
    CHECK(test, porter_holds(client, PORTER_EXPORT, 0, PORTER_EXPORT_BYTES));
    CHECK_EQ_U64(test, porter_book.exports, 1);
}

static void t_an_original_is_the_whole_file_to_save(ctest_t *test) {
    porter_client *client;
    CHECK(test, porter_start());
    client = porter_get("/media/2/original", "Range: bytes=0-9\r\n");
    CHECK(test, porter_settle(8));
    CHECK(test, porter_says(client, "HTTP/1.1 200 OK\r\n"));
    CHECK(test, porter_says(client, "Content-Disposition: attachment; filename=\"media-2.mp4\"\r\n"));
    CHECK(test, porter_says(client, "Accept-Ranges: none\r\n"));
    CHECK(test, porter_says(client, "Cache-Control: private, no-store\r\n"));
    CHECK(test, porter_holds(client, PORTER_VIDEO, 0, PORTER_VIDEO_BYTES));
    CHECK_EQ_U64(test, porter_book.sent, 1);
    CHECK_EQ_U64(test, porter_book.last_outcome, UPLOAD_SENT_WHOLE);
}

static void check_missing(ctest_t *test, const char *target) {
    porter_client *client = porter_get(target, NULL);
    CHECK(test, porter_settle(4));
    CHECK(test, porter_says(client, "HTTP/1.1 404 Not Found\r\n"));
    CHECK_EQ_U64(test, porter_body(client, NULL), client->out_len);
}

static void t_every_no_looks_the_same(ctest_t *test) {
    CHECK(test, porter_start());
    check_missing(test, "/media/77");
    check_missing(test, "/media/3");
    check_missing(test, "/media/export/1");
    check_missing(test, "/media/4");
    CHECK(test, porter_settle(2));
    CHECK_EQ_U64(test, porter_book.last_outcome, UPLOAD_SENT_MISSING);
    CHECK_EQ_U64(test, porter_book.sent, 1);
}

static void t_every_no_to_an_original_is_the_no_to_a_view(ctest_t *test) {
    porter_client *view;
    porter_client *original;
    CHECK(test, porter_start());
    check_missing(test, "/media/3/original");
    view = porter_get("/media/77", NULL);
    original = porter_get("/media/77/original", NULL);
    CHECK(test, porter_settle(4));
    CHECK_EQ_U64(test, view->out_len, original->out_len);
    CHECK_EQ_I64(test, memcmp(porter_out(view), porter_out(original), view->out_len), 0);
    CHECK_EQ_U64(test, porter_book.asked, 3);
}

static void t_no_event_before_the_token_is_checked(ctest_t *test) {
    mediakit_head spec = mediakit_get("/media/1");
    porter_client *client;
    CHECK(test, porter_start());
    spec.token = NULL;
    client = porter_ask(&spec);
    CHECK(test, porter_settle(4));
    CHECK(test, porter_says(client, "HTTP/1.1 401 Unauthorized\r\n"));
    spec = mediakit_get("/media/1");
    spec.fetch_site = "cross-site";
    client = porter_ask(&spec);
    CHECK(test, porter_settle(4));
    CHECK(test, porter_says(client, "HTTP/1.1 403 Forbidden\r\n"));
    CHECK_EQ_U64(test, porter_book.asked, 0);
}

static void t_the_page_and_its_script_make_no_event(ctest_t *test) {
    porter_client *page;
    porter_client *script;
    CHECK(test, porter_start());
    page = porter_get("/media", NULL);
    script = porter_get("/media/app.js", NULL);
    CHECK(test, porter_settle(3));
    CHECK(test, porter_says(page, "Content-Type: text/html; charset=utf-8\r\n"));
    CHECK(test, porter_says(script, "Content-Type: text/javascript; charset=utf-8\r\n"));
    CHECK_EQ_U64(test, porter_book.asked, 0);
}

CTEST_SUITE("mserve_download",
            {"a_photo_is_served_after_the_house_says_yes", t_a_photo_is_served_after_the_house_says_yes},
            {"a_file_of_three_parts_arrives_whole", t_a_file_of_three_parts_arrives_whole},
            {"an_iphone_video_is_served_as_one", t_an_iphone_video_is_served_as_one},
            {"an_export_comes_from_its_own_store_and_whole", t_an_export_comes_from_its_own_store_and_whole},
            {"an_original_is_the_whole_file_to_save", t_an_original_is_the_whole_file_to_save},
            {"every_no_looks_the_same", t_every_no_looks_the_same},
            {"every_no_to_an_original_is_the_no_to_a_view", t_every_no_to_an_original_is_the_no_to_a_view},
            {"no_event_before_the_token_is_checked", t_no_event_before_the_token_is_checked},
            {"the_page_and_its_script_make_no_event", t_the_page_and_its_script_make_no_event})
