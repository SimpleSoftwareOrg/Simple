#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/drv/mediaserve/tests/porter.h"

static void check_try_again(ctest_t *test, const char *target, uint64_t millis) {
    porter_client *client;
    CHECK(test, porter_start());
    client = porter_get(target, NULL);
    CHECK(test, porter_settle(3));
    porter_wait(millis);
    CHECK(test, porter_settle(2));
    CHECK(test, porter_says(client, "HTTP/1.1 503 Service Unavailable\r\n"));
    CHECK(test, porter_says(client, "Retry-After: 2\r\n"));
}

static void t_no_answer_or_a_failed_step_is_try_again(ctest_t *test) {
    check_try_again(test, "/media/8", MSERVE_ANSWER_MS);
    check_try_again(test, "/media/9", 0);
}

static void t_at_most_two_events_wait_in_the_house(ctest_t *test) {
    porter_client *clients[MSERVE_PERSON_CONNECTIONS];
    CHECK(test, porter_start());
    for (uint32_t index = 0; index < MSERVE_PERSON_CONNECTIONS; index++) clients[index] = porter_get("/media/1", NULL);
    porter_turn();
    porter_turn();
    CHECK_EQ_U64(test, porter_queued(), MSERVE_INBOX);
    CHECK(test, porter_settle(8));
    for (uint32_t index = 0; index < MSERVE_PERSON_CONNECTIONS; index++) {
        CHECK(test, porter_holds(clients[index], PORTER_PHOTO, 0, PORTER_PHOTO_BYTES));
    }
}

static void t_a_full_house_is_try_again_and_stops_nothing(ctest_t *test) {
    porter_client *client;
    CHECK(test, porter_start());
    for (uint32_t count = 0; count < PORTER_INBOX; count++) CHECK(test, porter_rule_push(count + 1u));
    client = porter_get("/media/1", NULL);
    porter_turn();
    porter_wait(MSERVE_ANSWER_MS);
    porter_turn();
    porter_turn();
    CHECK(test, porter_says(client, "HTTP/1.1 503 Service Unavailable\r\n"));
    CHECK(test, evhost_is_open(&porter_host));
    CHECK(test, porter_settle(3));
    CHECK_EQ_U64(test, porter_book.asked, 0);
}

static void t_nothing_is_asked_while_the_disk_is_low(ctest_t *test) {
    drv_turn turn = {.accept = true, .low_space = true};
    CHECK(test, porter_start());
    turn.starts = evhost_starts(&porter_host);
    CHECK(test, porter_get("/media/1", NULL) != NULL);
    porter_turn_as(&turn);
    porter_turn_as(&turn);
    CHECK_EQ_U64(test, porter_queued(), 0);
}

static void t_twenty_misses_end_the_questions(ctest_t *test) {
    porter_client *client = NULL;
    CHECK(test, porter_start());
    for (uint32_t count = 0; count <= MBOOK_MISSES; count++) {
        client = porter_get("/media/77", NULL);
        CHECK(test, porter_settle(3));
        client->gone = true;
        CHECK(test, porter_settle(1));
    }
    CHECK(test, porter_says(client, "HTTP/1.1 429 Too Many Requests\r\n"));
    CHECK_EQ_U64(test, porter_book.asked, MBOOK_MISSES);
}

static void t_slow_and_silent_clients_are_let_go(ctest_t *test) {
    porter_client *silent;
    porter_client *stalled;
    CHECK(test, porter_start());
    silent = porter_connect(mediakit_bytes("GET /media/1 HTTP/1.1\r\n"), 10);
    stalled = porter_get("/media/2", NULL);
    stalled->window = 100;
    CHECK(test, porter_settle(4));
    CHECK(test, !silent->closed && !stalled->closed);
    porter_wait(MSERVE_REQUEST_MS);
    CHECK(test, porter_settle(2));
    CHECK(test, silent->closed && stalled->closed);
    CHECK_EQ_U64(test, porter_book.sent, 0);
    porter_wait(MBOOK_PERMIT_MS);
    CHECK(test, porter_settle(2));
    CHECK_EQ_U64(test, porter_book.sent_bytes, 0);
    CHECK_EQ_U64(test, porter_book.last_outcome, UPLOAD_SENT_CUT);
}

static bool turns_for(uint32_t millis, uint32_t each) {
    drv_turn turn = {.starts = evhost_starts(&porter_host), .accept = true, .away_ms = each};
    for (uint32_t spent = 0; spent < millis; spent += each) {
        porter_wait(each);
        porter_turn_as(&turn);
        if (!porter_run()) return false;
    }
    return true;
}

static void t_the_wait_of_the_loop_ends_silent_clients(ctest_t *test) {
    porter_client *silent[MSERVE_CONNECTIONS];
    CHECK(test, porter_start());
    for (uint32_t index = 0; index < MSERVE_CONNECTIONS; index++) silent[index] = porter_connect(porter_content, 0);
    CHECK(test, turns_for(MSERVE_REQUEST_MS / 2, MSERVE_LISTEN_MS));
    CHECK(test, silent[0]->accepted && !silent[0]->closed);
    CHECK(test, turns_for(MSERVE_REQUEST_MS, MSERVE_LISTEN_MS));
    for (uint32_t index = 0; index < MSERVE_CONNECTIONS; index++) CHECK(test, silent[index]->closed);
}

static void t_a_program_that_was_away_costs_no_client_its_time(ctest_t *test) {
    porter_client *silent;
    CHECK(test, porter_start());
    silent = porter_connect(porter_content, 0);
    CHECK(test, porter_settle(1));
    CHECK(test, turns_for(1, 2 * MSERVE_REQUEST_MS));
    CHECK(test, silent->accepted && !silent->closed);
    CHECK(test, turns_for(MSERVE_REQUEST_MS + MSERVE_LISTEN_MS, MSERVE_LISTEN_MS));
    CHECK(test, silent->closed);
}

static void t_one_person_leaves_a_connection_for_the_others(ctest_t *test) {
    porter_client *slow[MSERVE_PERSON_CONNECTIONS];
    porter_client *more;
    porter_client *later;
    CHECK(test, porter_start());
    for (uint32_t index = 0; index < MSERVE_PERSON_CONNECTIONS; index++) {
        slow[index] = porter_get("/media/2", NULL);
        slow[index]->window = 100;
    }
    CHECK(test, porter_settle(4));
    more = porter_get("/media/1", NULL);
    CHECK(test, porter_settle(2));
    CHECK_EQ_U64(test, porter_status(more), MEDIA_STATUS_TRY_AGAIN);
    CHECK(test, !slow[0]->closed);
    slow[0]->gone = true;
    porter_wait(MSERVE_DRAIN_MS);
    CHECK(test, porter_settle(2));
    later = porter_get("/media/1", NULL);
    CHECK(test, porter_settle(4));
    CHECK_EQ_U64(test, porter_status(later), MEDIA_STATUS_OK);
}

static void t_an_unknown_clock_is_try_again(ctest_t *test) {
    porter_client *client;
    CHECK(test, porter_start());
    porter_wall_known = false;
    client = porter_get("/media/1", NULL);
    CHECK(test, porter_settle(3));
    CHECK(test, porter_says(client, "HTTP/1.1 503 Service Unavailable\r\n"));
}

static void t_a_wrong_configuration_is_refused(ctest_t *test) {
    static mserve driver;
    mserve_config config = porter_config();
    CHECK(test, mserve_init(&driver, &config));
    config.kinds.serve_kind = config.kinds.answer_kind;
    CHECK(test, !mserve_init(&driver, &config));
    config = porter_config();
    config.keys_ops = NULL;
    CHECK(test, !mserve_init(&driver, &config));
    config = porter_config();
    config.page.len = 0;
    CHECK(test, !mserve_init(&driver, &config));
    CHECK(test, !mserve_init(NULL, &config) && !mserve_init(&driver, NULL));
}

CTEST_SUITE("mserve_limits",
            {"no_answer_or_a_failed_step_is_try_again", t_no_answer_or_a_failed_step_is_try_again},
            {"at_most_two_events_wait_in_the_house", t_at_most_two_events_wait_in_the_house},
            {"a_full_house_is_try_again_and_stops_nothing", t_a_full_house_is_try_again_and_stops_nothing},
            {"nothing_is_asked_while_the_disk_is_low", t_nothing_is_asked_while_the_disk_is_low},
            {"twenty_misses_end_the_questions", t_twenty_misses_end_the_questions},
            {"slow_and_silent_clients_are_let_go", t_slow_and_silent_clients_are_let_go},
            {"the_wait_of_the_loop_ends_silent_clients", t_the_wait_of_the_loop_ends_silent_clients},
            {"a_program_that_was_away_costs_no_client_its_time", t_a_program_that_was_away_costs_no_client_its_time},
            {"one_person_leaves_a_connection_for_the_others", t_one_person_leaves_a_connection_for_the_others},
            {"an_unknown_clock_is_try_again", t_an_unknown_clock_is_try_again},
            {"a_wrong_configuration_is_refused", t_a_wrong_configuration_is_refused})
