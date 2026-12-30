#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/pageread/tests/kit.h"


static const char url[] = "https://form.test.example/new";
static const char send_button[] =
    "{\"role\":\"button\",\"name\":\"Send\",\"box\":[100,300,80,40],\"enabled\":true}\n";

static void line_start(ctest_t *test) {
    pageread_kit_reset();
    CHECK(test, pageread_kit_start());
    CHECK(test, pageread_kit_run());
}

static kit_ask line_ask(void) {
    return pageread_kit_question(PAGEREAD_KIND_LOCATE, PAGETREE_ROLE_BUTTON, "Send");
}

static void line_settle(void) {
    pageread_kit_turn();
    (void)pageread_kit_run();
}

static void line_pass(uint64_t millis) {
    simclock_advance(&pageread_kit.clock, millis);
    line_settle();
}

static uint32_t line_answers(void) {
    return pageread_kit_state()->count;
}

static void line_silence(ctest_t *test) {
    line_start(test);
    static kit_ask ask;
    ask = line_ask();
    CHECK(test, pageread_kit_ask_now(&ask, 1u));
    line_pass(KIT_LIMIT_MS - 1u);
    CHECK_EQ_U64(test, line_answers(), 0u);
    CHECK(test, pageread_asking(&pageread_kit.driver));
    line_pass(1u);
    CHECK(test, pageread_kit_answered(1u, PAGEREAD_SILENT));
    CHECK_EQ_U64(test, pageread_kit.reader.closes, 1u);
    CHECK(test, !pageread_asking(&pageread_kit.driver));
}

static void line_half_a_line(ctest_t *test) {
    line_start(test);
    static kit_ask ask;
    ask = line_ask();
    CHECK(test, pageread_kit_ask_now(&ask, 1u));
    CHECK(test, readsim_say_text(&pageread_kit.reader, "{\"page\":2,\"ask\":"));
    line_settle();
    line_pass(KIT_LIMIT_MS);
    CHECK(test, pageread_kit_answered(1u, PAGEREAD_SILENT));
    CHECK_EQ_U64(test, pageread_kit_judge(&ask, url, send_button), PAGEREAD_YES);
}

static void line_small_pieces(ctest_t *test) {
    line_start(test);
    static kit_ask ask;
    ask = line_ask();
    pageread_kit.reader.recv_chunk = 7u;
    pageread_kit.reader.send_chunk = 3u;
    CHECK(test, pageread_kit_ask_now(&ask, 1u));
    for (uint32_t turns = 0u; turns < 8u; turns++) {
        line_settle();
    }
    CHECK(test, pageread_kit_say_page(pageread_kit_number(), url, send_button));
    for (uint32_t turns = 0u; turns < 64u; turns++) {
        line_settle();
    }
    CHECK(test, pageread_kit_answered(1u, PAGEREAD_YES));
    CHECK_EQ_U64(test, line_answers(), 1u);
}

static void line_two_answers(ctest_t *test) {
    line_start(test);
    static kit_ask ask;
    ask = line_ask();
    CHECK(test, pageread_kit_ask_now(&ask, 1u));
    CHECK(test, pageread_kit_say_page(pageread_kit_number(), url, send_button));
    CHECK(test, pageread_kit_say_page(pageread_kit_number(), url, ""));
    line_settle();
    line_settle();
    CHECK(test, pageread_kit_answered(1u, PAGEREAD_YES));
    CHECK_EQ_U64(test, line_answers(), 1u);
    CHECK(test, pageread_kit_ask_now(&ask, 2u));
    line_settle();
    CHECK_EQ_U64(test, line_answers(), 1u);
}

static void line_late_answer(ctest_t *test) {
    line_start(test);
    static kit_ask ask;
    ask = line_ask();
    CHECK(test, pageread_kit_ask_now(&ask, 1u));
    uint32_t old = pageread_kit_number();
    line_pass(KIT_LIMIT_MS);
    CHECK(test, pageread_kit_ask_now(&ask, 2u));
    CHECK_EQ_U64(test, pageread_kit_number(), old + 1u);
    CHECK(test, pageread_kit_say_page(old, url, send_button));
    line_settle();
    CHECK_EQ_U64(test, line_answers(), 1u);
    CHECK(test, pageread_kit_say_page(old + 1u, url, ""));
    line_settle();
    CHECK(test, pageread_kit_answered(2u, PAGEREAD_NONE));
    CHECK_EQ_U64(test, pageread_get_counts(&pageread_kit.driver).late_answers, 1u);
}

static void line_bad_and_too_long(ctest_t *test) {
    static char long_line[PAGETREE_LINE_MAX + 100];
    line_start(test);
    static kit_ask ask;
    ask = line_ask();
    CHECK_EQ_U64(test, pageread_kit_judge(&ask, url, "{\"role\":\"nothing\"}\n"), PAGEREAD_UNUSABLE);
    CHECK(test, pageread_kit_ask_now(&ask, 70u));
    CHECK(test, pageread_kit_say_page(pageread_kit_number(), url, "{\"cut\":true}\n"));
    line_settle();
    CHECK(test, pageread_kit_answered(70u, PAGEREAD_UNUSABLE));
    CHECK(test, pageread_kit_ask_now(&ask, 71u));
    memset(long_line, 'a', sizeof long_line);
    long_line[sizeof long_line - 1u] = '\n';
    CHECK(test, readsim_say(&pageread_kit.reader, long_line, sizeof long_line));
    line_settle();
    line_settle();
    CHECK(test, pageread_kit_answered(71u, PAGEREAD_UNUSABLE));
}

static void line_reader_gone(ctest_t *test) {
    line_start(test);
    static kit_ask ask;
    ask = line_ask();
    CHECK(test, pageread_kit_ask_now(&ask, 1u));
    readsim_hang_up(&pageread_kit.reader);
    line_settle();
    CHECK(test, pageread_kit_answered(1u, PAGEREAD_SILENT));
    pageread_kit.reader.refuses = true;
    CHECK(test, pageread_kit_ask_now(&ask, 2u));
    line_pass(KIT_LIMIT_MS / 2u);
    CHECK_EQ_U64(test, line_answers(), 1u);
    pageread_kit.reader.refuses = false;
    line_pass(PAGEREAD_RETRY_MS);
    CHECK(test, pageread_kit_say_page(pageread_kit_number(), url, send_button));
    line_settle();
    CHECK(test, pageread_kit_answered(2u, PAGEREAD_YES));
    pageread_kit.reader.refuses = true;
    CHECK(test, pageread_kit_ask_now(&ask, 3u));
    line_pass(KIT_LIMIT_MS);
    CHECK(test, pageread_kit_answered(3u, PAGEREAD_SILENT));
}

static void line_cancel_in_the_middle(ctest_t *test) {
    line_start(test);
    static kit_ask ask;
    ask = line_ask();
    CHECK(test, pageread_kit_ask_now(&ask, 1u));
    CHECK(test, pageread_kit_ask_now(&ask, 2u));
    CHECK(test, pageread_kit_ask_now(&ask, 3u));
    uint32_t closes = pageread_kit.reader.closes;
    CHECK(test, pageread_kit_cancel());
    CHECK(test, !pageread_kit.reader.open);
    CHECK_EQ_U64(test, pageread_kit.reader.closes, closes + 1u);
    line_settle();
    CHECK_EQ_U64(test, line_answers(), 3u);
    for (uint32_t index = 0u; index < 3u; index++) {
        CHECK_EQ_U64(test, pageread_kit_state()->done[index].request_num, index + 1u);
        CHECK_EQ_U64(test, pageread_kit_state()->done[index].outcome, PAGEREAD_SILENT);
    }
    CHECK_EQ_U64(test, pageread_kit_judge(&ask, url, send_button), PAGEREAD_YES);
}

static void line_full_queue(ctest_t *test) {
    line_start(test);
    static kit_ask ask;
    ask = line_ask();
    for (uint32_t index = 1u; index <= PAGEREAD_WAITING_MOST + 1u; index++) {
        CHECK(test, pageread_kit_ask_now(&ask, index));
    }
    CHECK_EQ_U64(test, line_answers(), 0u);
    CHECK(test, pageread_kit_ask_now(&ask, 10u));
    line_settle();
    CHECK(test, pageread_kit_answered(10u, PAGEREAD_SILENT));
    for (uint32_t index = 1u; index <= PAGEREAD_WAITING_MOST + 1u; index++) {
        CHECK(test, pageread_kit_say_page(pageread_kit_number(), url, send_button));
        line_settle();
        CHECK(test, pageread_kit_answered(index, PAGEREAD_YES));
        line_settle();
    }
    CHECK_EQ_U64(test, line_answers(), 10u);
    CHECK(test, !pageread_asking(&pageread_kit.driver));
}

static void line_restart(ctest_t *test) {
    static unsigned char wire[256];
    line_start(test);
    static kit_ask ask;
    ask = line_ask();
    uint32_t len = pageread_kit_wire(&ask, 5u, wire);
    CHECK(test, pageread_kit_deliver(KIT_OUT_WANTED, wire, len, true));
    line_settle();
    CHECK(test, pageread_kit_answered(5u, PAGEREAD_SILENT));
    CHECK_EQ_U64(test, pageread_kit.reader.connects, 0u);
    CHECK(test, pageread_kit_ask_now(&ask, 6u));
    uint32_t old = pageread_kit_number();
    CHECK(test, pageread_kit_restart());
    line_settle();
    CHECK(test, pageread_kit_answered(6u, PAGEREAD_SILENT));
    CHECK_EQ_U64(test, line_answers(), 2u);
    simclock_advance(&pageread_kit.clock, 50u);
    CHECK(test, pageread_kit_restart());
    CHECK(test, pageread_kit_ask_now(&ask, 7u));
    CHECK(test, pageread_kit_number() != old);
}

static void line_bad_requests(ctest_t *test) {
    static unsigned char wire[256];
    line_start(test);
    static kit_ask ask;
    ask = line_ask();
    ask.name = "a\nread 1";
    CHECK(test, pageread_kit_ask_now(&ask, 1u));
    line_settle();
    CHECK(test, pageread_kit_answered(1u, PAGEREAD_BAD_REQUEST));
    CHECK_EQ_U64(test, pageread_kit.reader.sent_len, 0u);
    ask = line_ask();
    uint32_t len = pageread_kit_wire(&ask, 2u, wire);
    CHECK(test, pageread_kit_deliver(KIT_OUT_WANTED, wire, len - 1u, false));
    CHECK(test, pageread_kit_deliver(KIT_OUT_WANTED, wire, 40u, false));
    line_settle();
    line_settle();
    CHECK_EQ_U64(test, line_answers(), 3u);
    CHECK(test, pageread_kit_answered(2u, PAGEREAD_BAD_REQUEST));
    ask.path = "new";
    CHECK(test, pageread_kit_ask_now(&ask, 4u));
    line_settle();
    CHECK(test, pageread_kit_answered(4u, PAGEREAD_BAD_REQUEST));
}

static void line_names_are_quoted(ctest_t *test) {
    line_start(test);
    static kit_ask ask;
    ask = pageread_kit_question(PAGEREAD_KIND_READY, PAGETREE_ROLE_ENTRY, "a \"b\" \\c");
    CHECK(test, pageread_kit_ask_now(&ask, 1u));
    CHECK(test, strstr(readsim_last_question(&pageread_kit.reader), " [\"a \\\"b\\\" \\\\c\"]\n") != NULL);
}

CTEST_SUITE("pageread_line",
            {"line_silence", line_silence},
            {"line_half_a_line", line_half_a_line},
            {"line_small_pieces", line_small_pieces},
            {"line_two_answers", line_two_answers},
            {"line_late_answer", line_late_answer},
            {"line_bad_and_too_long", line_bad_and_too_long},
            {"line_reader_gone", line_reader_gone},
            {"line_cancel_in_the_middle", line_cancel_in_the_middle},
            {"line_full_queue", line_full_queue},
            {"line_restart", line_restart},
            {"line_bad_requests", line_bad_requests},
            {"line_names_are_quoted", line_names_are_quoted})
