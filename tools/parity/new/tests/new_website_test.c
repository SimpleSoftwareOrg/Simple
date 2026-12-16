#include "ctest/ctest.h"
#include "tools/parity/new/tests/newkit.h"
#include "tools/parity/new/tests/sitefake.h"

static const char calls[] =
    "call token:caller01 calendar.upcoming {}\n"
    "call token:caller01 calendar.find {\"date\":\"2026-01-02\"}\n"
    "call token:caller01 calendar.series {}\n"
    "call token:caller01 reservations.list {\"event_id\":\"a1a2a3a4-b1b2-4c1c-8d1d-e1e2e3e4e5e1\"}\n"
    "call token:caller01 reservations.get {\"reservation_id\":\"c0c1c2c3-d0d1-4e0e-9f0f-a0a1a2a3a401\"}\n";

static const char upcoming_reply[] =
    "2 0 {\"now_utc\":\"2026-01-01T00:01:50Z\",\"count\":1,\"events\":[{\"name\":\"North Evening\","
    "\"start_utc\":\"2026-01-02T20:00:00Z\",\"end_utc\":\"2026-01-03T02:00:00Z\",\"brand\":\"Example Club\",\"kind\":\"party\","
    "\"sold_out\":false,\"url\":\"https://club.example/events/north-evening-01-02\"}]}";

static const char find_reply[] =
    "3 0 1 event on the night of 2026-01-02 (local time).\\n2026-01-02 22:00-04:00 North Evening | series: none | "
    "status: published | id: a1a2a3a4-b1b2-4c1c-8d1d-e1e2e3e4e5e1\\n";

static const char list_reply[] =
    "5 0 1 reservation for event a1a2a3a4-b1b2-4c1c-8d1d-e1e2e3e4e5e1 \"North Evening\", starts 2026-01-02 22:00.\\n"
    "c0c1c2c3-d0d1-4e0e-9f0f-a0a1a2a3a401 | 22:15 | table K7 | party 3 | Todor Example | active | in sync\\n";

static const char get_reply[] =
    "6 0 Reservation c0c1c2c3-d0d1-4e0e-9f0f-a0a1a2a3a401: in sync.\\n"
    "event: a1a2a3a4-b1b2-4c1c-8d1d-e1e2e3e4e5e1 \"North Evening\", starts 2026-01-02 22:00\\ntable: K7\\nparty: 3\\n"
    "arrival: 22:15 local\\nstatus: active\\nname: Todor Example\\nphone: +000 111 222 333\\nemail: todor@guest.example\\n"
    "language: en\\nnotes: By the window\\ncreated: 2025-12-31 11:00\\nupdated: 2025-12-31 11:07\\ncancelled: -\\n"
    "waiting for the website: -\\nchanged on the website: -\\nhistory: none\\n";

static void t_the_reads_answer_whole(ctest_t *test) {
    CHECK_EQ_I64(test, sitefake_read(calls), PARITY_NEW_OK);
    CHECK_EQ_STR(test, newkit_line(2), upcoming_reply);
    CHECK_EQ_STR(test, newkit_line(3), find_reply);
    CHECK_EQ_STR(test, newkit_line(4), "4 0 0 series.\\n");
    CHECK_EQ_STR(test, newkit_line(5), list_reply);
    CHECK_EQ_STR(test, newkit_line(6), get_reply);
}

static void check_written(ctest_t *test, sitefake_change change, sitefake_first first, uint32_t sent) {
    sitefake_story story = {change, first, NULL};
    CHECK_EQ_I64(test, sitefake_run(&story, 0), PARITY_NEW_OK);
    CHECK(test, sitefake_change_answered() && sitefake_reads_answered());
    CHECK_EQ_U64(test, sitefake_sent(), sent);
    CHECK_EQ_U64(test, sitefake_landed(), 1);
    CHECK(test, sitefake_holds_change() && sitefake_shown() && sitefake_nothing_waits());
}

static void t_a_change_is_written_once_and_read_back(ctest_t *test) {
    check_written(test, SITEFAKE_BOOK, SITEFAKE_ANSWERED, 1);
    check_written(test, SITEFAKE_UPDATE, SITEFAKE_ANSWERED, 1);
    check_written(test, SITEFAKE_CANCEL, SITEFAKE_ANSWERED, 1);
}

static void t_a_write_that_landed_unanswered_is_not_sent_again(ctest_t *test) {
    check_written(test, SITEFAKE_BOOK, SITEFAKE_LANDED_UNANSWERED, 1);
    check_written(test, SITEFAKE_UPDATE, SITEFAKE_LANDED_UNANSWERED, 1);
    check_written(test, SITEFAKE_CANCEL, SITEFAKE_LANDED_UNANSWERED, 1);
}

static void t_a_write_that_was_lost_is_sent_again(ctest_t *test) {
    check_written(test, SITEFAKE_BOOK, SITEFAKE_LOST_UNANSWERED, 2);
    check_written(test, SITEFAKE_UPDATE, SITEFAKE_LOST_UNANSWERED, 2);
    check_written(test, SITEFAKE_CANCEL, SITEFAKE_LOST_UNANSWERED, 2);
}

CTEST_SUITE("new_website", {"the_reads_answer_whole", t_the_reads_answer_whole},
            {"a_change_is_written_once_and_read_back", t_a_change_is_written_once_and_read_back},
            {"a_write_that_landed_unanswered_is_not_sent_again", t_a_write_that_landed_unanswered_is_not_sent_again},
            {"a_write_that_was_lost_is_sent_again", t_a_write_that_was_lost_is_sent_again})
