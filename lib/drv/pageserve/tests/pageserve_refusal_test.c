#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/pageserve/tests/pageserve_kit.h"

enum { HEAD_ROOM = 9000, HEAD_LIMIT = 8192 };

static const char LOOK[] = "/look?at=/&wide=412&line=38";

static pageserve_kit_client *pageserve_refusal_seen(const pageserve_kit_ask *ask) {
    pageserve_kit_client *client = pageserve_kit_send(ask);
    pageserve_kit_turns(2);
    return client;
}

static void pageserve_somebody_unknown_gets_the_shell_and_the_clubs_page(ctest_t *test) {
    static const uint8_t standings[] = {PAGESERVE_NOBODY, PAGESERVE_KNOWN, PAGESERVE_LEFT, PAGESERVE_PAUSED};
    CHECK(test, pageserve_kit_start());
    for (size_t index = 0; index < sizeof standings; index++) {
        pageserve_kit_asked.person.standing = standings[index];
        CHECK_EQ_U64(test, pageserve_kit_told_target("/"), 200);
        CHECK_EQ_U64(test, pageserve_kit_told_target(LOOK), 200);
        CHECK_EQ_U64(test, pageserve_kit_asked.ask.person.standing, standings[index]);
    }
}

static void pageserve_not_ready_says_when_to_come_back(ctest_t *test) {
    pageserve_kit_ask ask = pageserve_kit_get("/");
    pageserve_kit_client *client;
    CHECK(test, pageserve_kit_start());
    pageserve_kit_keys.age_known = 0;
    client = pageserve_refusal_seen(&ask);
    CHECK_EQ_U64(test, pageserve_kit_status(client), 503);
    CHECK(test, pageserve_kit_says(client, "\r\nRetry-After: 2\r\n") && pageserve_kit_body_is(client, "{}"));
    CHECK_EQ_U64(test, pageserve_kit_told_target(LOOK), 503);
}

static void pageserve_keys_are_too_old_after_a_day(ctest_t *test) {
    CHECK(test, pageserve_kit_start());
    pageserve_kit_keys.age_s = 86399;
    CHECK_EQ_U64(test, pageserve_kit_told_target(LOOK), 200);
    pageserve_kit_keys.age_s = 86400;
    CHECK_EQ_U64(test, pageserve_kit_told_target(LOOK), 503);
    pageserve_kit_keys.age_s = 0;
    pageserve_kit_keys.store.n_keys = 0;
    CHECK_EQ_U64(test, pageserve_kit_told_target(LOOK), 503);
}

static void pageserve_refusal_turn_without_log(const char *target, ctest_t *test) {
    pageserve_kit_ask ask = pageserve_kit_get(target);
    pageserve_kit_client *client = pageserve_kit_send(&ask);
    drv port = pageserve_driver(&pageserve_kit_driver);
    drv_turn turn = {.starts = 1, .accept = true, .low_space = false, .away_ms = 0};
    port.ops->turn(port.self, &turn);
    CHECK_EQ_U64(test, pageserve_kit_status(client), 503);
}

static void pageserve_without_the_time_or_the_log_nothing_opens(ctest_t *test) {
    CHECK(test, pageserve_kit_start());
    pageserve_kit_wall_known = false;
    CHECK_EQ_U64(test, pageserve_kit_told_target(LOOK), 503);
    CHECK_EQ_U64(test, pageserve_kit_told_target("/"), 503);
    pageserve_kit_wall_known = true;
    CHECK_EQ_U64(test, pageserve_kit_told_target("/"), 200);
    evhost_close(&pageserve_kit_host);
    pageserve_refusal_turn_without_log("/look?at=/&wide=412&line=38", test);
    pageserve_refusal_turn_without_log("/", test);
}

static void pageserve_a_wrong_target_is_a_bad_request(ctest_t *test) {
    CHECK(test, pageserve_kit_start());
    CHECK_EQ_U64(test, pageserve_kit_told_target("/look"), 400);
    CHECK_EQ_U64(test, pageserve_kit_told_target("/look?"), 400);
    CHECK_EQ_U64(test, pageserve_kit_told_look("at=/&wide=412"), 400);
    CHECK_EQ_U64(test, pageserve_kit_told_look("at=/&wide=412&line=81"), 400);
    CHECK_EQ_U64(test, pageserve_kit_asked.begins, 0);
    pageserve_kit_asked.refuses = true;
    CHECK_EQ_U64(test, pageserve_kit_told_target(LOOK), 400);
    CHECK_EQ_U64(test, pageserve_kit_asked.begins, 1);
    CHECK_EQ_U64(test, pageserve_kit_asked.steps + pageserve_kit_asked.drops, 0);
}

static void pageserve_only_get_is_a_method(ctest_t *test) {
    static const char *const targets[] = {"/", "/look?at=/&wide=412&line=38", "/app/in", "/app/bfd2632829b8/club.js"};
    pageserve_kit_ask ask = pageserve_kit_get("/");
    CHECK(test, pageserve_kit_start());
    ask.method = "POST";
    ask.origin = pageserve_kit_origin;
    for (size_t index = 0; index < sizeof targets / sizeof targets[0]; index++) {
        pageserve_kit_client *client;
        ask.target = targets[index];
        client = pageserve_refusal_seen(&ask);
        CHECK_EQ_U64(test, pageserve_kit_status(client), 405);
        CHECK(test, pageserve_kit_says(client, "\r\nAllow: GET\r\n"));
        client->gone = true;
        pageserve_kit_turns(1);
    }
    ask.target = "/press";
    CHECK_EQ_U64(test, pageserve_kit_told(&ask), 404);
}

static void pageserve_another_method_needs_our_origin_first(ctest_t *test) {
    static const char *const methods[] = {"HEAD", "POST", "PUT"};
    pageserve_kit_ask ask = pageserve_kit_get("/");
    CHECK(test, pageserve_kit_start());
    for (size_t index = 0; index < sizeof methods / sizeof methods[0]; index++) {
        ask.method = methods[index];
        ask.origin = NULL;
        CHECK_EQ_U64(test, pageserve_kit_told(&ask), 403);
        ask.origin = pageserve_kit_origin;
        CHECK_EQ_U64(test, pageserve_kit_told(&ask), 405);
    }
}

static void pageserve_a_get_has_no_body(ctest_t *test) {
    pageserve_kit_ask ask = pageserve_kit_get(LOOK);
    CHECK(test, pageserve_kit_start());
    ask.extra = "Content-Length: 2\r\n";
    CHECK_EQ_U64(test, pageserve_kit_told(&ask), 400);
    ask.extra = "Transfer-Encoding: chunked\r\n";
    CHECK_EQ_U64(test, pageserve_kit_told(&ask), 400);
    ask.extra = "Not a header\r\n";
    CHECK_EQ_U64(test, pageserve_kit_told(&ask), 400);
    CHECK_EQ_U64(test, pageserve_kit_asked.begins, 0);
}

static void pageserve_only_our_own_script_may_look(ctest_t *test) {
    static const char *const elsewhere[] = {"cross-site", "same-site", "other", NULL};
    pageserve_kit_ask ask = pageserve_kit_get(LOOK);
    CHECK(test, pageserve_kit_start());
    for (size_t index = 0; index < sizeof elsewhere / sizeof elsewhere[0]; index++) {
        ask.fetch_site = elsewhere[index];
        CHECK_EQ_U64(test, pageserve_kit_told(&ask), 403);
    }
    ask = pageserve_kit_get(LOOK);
    ask.origin = "https://other.example.org";
    CHECK_EQ_U64(test, pageserve_kit_told(&ask), 403);
    CHECK_EQ_U64(test, pageserve_kit_asked.begins, 0);
}

static void pageserve_a_link_from_elsewhere_opens_the_shell_only(ctest_t *test) {
    pageserve_kit_ask ask = pageserve_kit_get("/nights");
    CHECK(test, pageserve_kit_start());
    ask.fetch_site = "cross-site";
    CHECK_EQ_U64(test, pageserve_kit_told(&ask), 200);
    ask.target = "/app/in";
    CHECK_EQ_U64(test, pageserve_kit_told(&ask), 200);
    ask.target = "/app/bfd2632829b8/club.js";
    CHECK_EQ_U64(test, pageserve_kit_told(&ask), 403);
}

static size_t pageserve_refusal_head(char *head, size_t wanted) {
    pageserve_kit_ask ask = pageserve_kit_get("/");
    size_t len;
    ask.extra = "X-Fill: ";
    len = pageserve_kit_write_ask(&ask, head, HEAD_ROOM);
    if (len < 4 || wanted < len) return 0;
    memset(head + len - 2, 'a', wanted - len);
    memcpy(head + wanted - 4, "\r\n\r\n", 4);
    return wanted;
}

static void pageserve_a_head_has_at_most_8192_bytes(ctest_t *test) {
    static char head[HEAD_ROOM];
    pageserve_kit_client *client;
    CHECK(test, pageserve_kit_start());
    client = pageserve_kit_connect(head, pageserve_refusal_head(head, HEAD_LIMIT));
    pageserve_kit_turns(2);
    CHECK_EQ_U64(test, pageserve_kit_status(client), 200);
    client = pageserve_kit_connect(head, pageserve_refusal_head(head, HEAD_LIMIT + 1));
    pageserve_kit_turns(2);
    CHECK_EQ_U64(test, pageserve_kit_status(client), 431);
    CHECK(test, client->closed);
}

static void pageserve_a_refused_stranger_holds_no_place(ctest_t *test) {
    pageserve_kit_ask ask = pageserve_kit_get("/");
    pageserve_kit_client *stranger;
    CHECK(test, pageserve_kit_start());
    ask.token = NULL;
    stranger = pageserve_kit_send(&ask);
    stranger->window = 0;
    pageserve_kit_turns(1);
    CHECK(test, stranger->closed);
    CHECK_EQ_U64(test, pageserve_kit_open_slots(), 0);
}

CTEST_SUITE("pageserve_refusal",
            {"somebody_unknown_gets_the_shell_and_the_clubs_page", pageserve_somebody_unknown_gets_the_shell_and_the_clubs_page},
            {"not_ready_says_when_to_come_back", pageserve_not_ready_says_when_to_come_back},
            {"keys_are_too_old_after_a_day", pageserve_keys_are_too_old_after_a_day},
            {"without_the_time_or_the_log_nothing_opens", pageserve_without_the_time_or_the_log_nothing_opens},
            {"a_wrong_target_is_a_bad_request", pageserve_a_wrong_target_is_a_bad_request},
            {"only_get_is_a_method", pageserve_only_get_is_a_method}, {"a_get_has_no_body", pageserve_a_get_has_no_body},
            {"another_method_needs_our_origin_first", pageserve_another_method_needs_our_origin_first},
            {"only_our_own_script_may_look", pageserve_only_our_own_script_may_look},
            {"a_link_from_elsewhere_opens_the_shell_only", pageserve_a_link_from_elsewhere_opens_the_shell_only},
            {"a_head_has_at_most_8192_bytes", pageserve_a_head_has_at_most_8192_bytes},
            {"a_refused_stranger_holds_no_place", pageserve_a_refused_stranger_holds_no_place})
