#include <string.h>

#include "apps/demo/file/demo_a_so_bytes.h"
#include "apps/demo/file/demo_b_so_bytes.h"
#include "apps/demo/file/demo_other_so_bytes.h"
#include "apps/demo/host/tests/next_kit.h"
#include "ctest/ctest.h"

enum { LOOK = ROOTLOAD_LOOK_MS, KEEP = ROOTLOAD_KEEP_MS };

static order_kit_file file_a(uint32_t number) {
    return (order_kit_file){.bytes = demo_a_so_bytes, .size = demo_a_so_bytes_len, .number = number};
}

static order_kit_file file_b(uint32_t number) {
    return (order_kit_file){.bytes = demo_b_so_bytes, .size = demo_b_so_bytes_len, .number = number};
}

static order_kit_file file_other(uint32_t number) {
    return (order_kit_file){.bytes = demo_other_so_bytes, .size = demo_other_so_bytes_len, .number = number};
}

static bool answer_is(rootanswer_state state, uint64_t number, uint64_t tries) {
    const rootanswer *answer = next_kit_answer();
    return answer->state == state && answer->number == number && answer->tries == tries;
}

static bool names(order_kit_file file) {
    return order_kit_give(file) && strcmp(next_kit_answer()->running, order_kit_hex) == 0;
}

static bool started_with_a(void) {
    return order_kit_give(file_a(1)) && strcmp(next_kit_start(), "started") == 0 && next_kit_look(LOOK) == ROOTSWAP_NOTHING;
}

static bool exchanged_for_b(void) {
    return started_with_a() && order_kit_give(file_b(2)) && next_kit_switch(2 * LOOK) && next_kit_look(3 * LOOK) == ROOTSWAP_NOTHING;
}

static void t_the_first_application_is_kept_at_once(ctest_t *test) {
    CHECK(test, started_with_a());
    CHECK(test, answer_is(ROOTANSWER_KEPT, 1, 0));
    CHECK(test, names(file_a(1)));
}

static void t_the_new_one_is_kept_after_sixty_seconds(ctest_t *test) {
    CHECK(test, started_with_a() && order_kit_give(file_b(2)));
    CHECK_EQ_I64(test, next_kit_look(2 * LOOK), ROOTSWAP_FOUND);
    CHECK(test, next_kit_try(2 * LOOK) && answer_is(ROOTANSWER_TRYING, 2, 1));
    next_kit_end((rootswap_ended){.end = ROOTSWAP_SWITCHED, .sentence = ""});
    CHECK_EQ_I64(test, next_kit_look(3 * LOOK), ROOTSWAP_NOTHING);
    CHECK(test, answer_is(ROOTANSWER_SERVING, 2, 1) && names(file_a(1)));
    CHECK_EQ_I64(test, next_kit_look(2 * LOOK + KEEP), ROOTSWAP_NOTHING);
    CHECK(test, answer_is(ROOTANSWER_SERVING, 2, 1));
    CHECK_EQ_I64(test, next_kit_look(3 * LOOK + KEEP), ROOTSWAP_NOTHING);
    CHECK(test, answer_is(ROOTANSWER_KEPT, 2, 1) && names(file_b(2)));
}

static void t_another_order_waits_sixty_seconds(ctest_t *test) {
    CHECK(test, exchanged_for_b() && order_kit_give(file_other(3)));
    CHECK_EQ_I64(test, next_kit_look(4 * LOOK), ROOTSWAP_NOTHING);
    CHECK(test, answer_is(ROOTANSWER_SERVING, 2, 1));
    CHECK_EQ_I64(test, next_kit_look(3 * LOOK + KEEP), ROOTSWAP_NOTHING);
    CHECK(test, answer_is(ROOTANSWER_REFUSED, 3, 0));
    CHECK_EQ_STR(test, next_kit_answer()->sentence, "the application is refused: it was built for another version of the program");
    CHECK(test, names(file_b(2)) && next_kit_runs(file_b(2)));
}

static void t_the_way_back_does_not_wait(ctest_t *test) {
    CHECK(test, exchanged_for_b() && order_kit_give(file_a(3)));
    CHECK(test, next_kit_switch(4 * LOOK) && next_kit_look(5 * LOOK) == ROOTSWAP_NOTHING);
    CHECK(test, answer_is(ROOTANSWER_KEPT, 3, 1) && next_kit_runs(file_a(3)) && names(file_a(3)));
}

static void t_the_way_back_ends_the_wait_for_ready(ctest_t *test) {
    CHECK(test, started_with_a() && order_kit_give(file_b(2)));
    CHECK_EQ_I64(test, next_kit_look(2 * LOOK), ROOTSWAP_FOUND);
    CHECK(test, next_kit_try(2 * LOOK) && !next_kit_wants_back(3 * LOOK));
    CHECK(test, order_kit_give(file_a(3)) && next_kit_wants_back(4 * LOOK));
    next_kit_end((rootswap_ended){.end = ROOTSWAP_BACK, .wanted = true, .sentence = ""});
    CHECK_EQ_I64(test, next_kit_look(5 * LOOK), ROOTSWAP_NOTHING);
    CHECK(test, answer_is(ROOTANSWER_KEPT, 3, 0) && next_kit_runs(file_a(3)));
}

static void t_a_failed_one_is_answered_and_not_tried_again(ctest_t *test) {
    CHECK(test, started_with_a() && order_kit_give(file_b(2)));
    CHECK_EQ_I64(test, next_kit_look(2 * LOOK), ROOTSWAP_FOUND);
    CHECK(test, next_kit_try(2 * LOOK));
    next_kit_end((rootswap_ended){.end = ROOTSWAP_BACK, .sentence = "it did not start"});
    CHECK_EQ_I64(test, next_kit_look(3 * LOOK), ROOTSWAP_NOTHING);
    CHECK(test, answer_is(ROOTANSWER_REFUSED, 2, 1));
    CHECK_EQ_STR(test, next_kit_answer()->sentence, "it did not start");
    CHECK_EQ_I64(test, next_kit_look(4 * LOOK), ROOTSWAP_NOTHING);
    CHECK(test, order_kit_give(file_b(3)) && next_kit_look(5 * LOOK) == ROOTSWAP_FOUND);
}

static void t_after_two_ends_the_order_is_refused(ctest_t *test) {
    CHECK(test, exchanged_for_b());
    CHECK_EQ_STR(test, next_kit_start_again(), "started");
    CHECK(test, next_kit_runs(file_a(1)) && order_kit_give(file_b(2)));
    CHECK(test, next_kit_switch(LOOK) && answer_is(ROOTANSWER_TRYING, 2, 2));
    CHECK_EQ_STR(test, next_kit_start_again(), "started");
    CHECK(test, next_kit_runs(file_a(1)) && order_kit_give(file_b(2)));
    CHECK_EQ_I64(test, next_kit_look(LOOK), ROOTSWAP_NOTHING);
    CHECK(test, answer_is(ROOTANSWER_REFUSED, 2, 2));
    CHECK_EQ_STR(test, next_kit_answer()->sentence, "the program ended twice with this application");
}

static void t_an_answer_that_cannot_be_written_stops_the_exchange(ctest_t *test) {
    CHECK(test, started_with_a() && order_kit_give(file_b(2)));
    CHECK_EQ_I64(test, next_kit_look(2 * LOOK), ROOTSWAP_FOUND);
    CHECK(test, next_kit_let_write(false) && !next_kit_try(2 * LOOK));
    CHECK(test, next_kit_let_write(true) && next_kit_try(2 * LOOK));
}

static void t_a_file_that_is_gone_gives_way_to_the_order(ctest_t *test) {
    static const char LOST[] = "application 1\nrunning 00112233445566778899aabbccddeeff00112233445566778899aabbccddeeff\n"
                               "number 1\ntries 0\nstate kept\nsaid \n";
    CHECK(test, started_with_a() && order_kit_give(file_b(2)));
    CHECK(test, order_kit_put("application", LOST, sizeof LOST - 1u));
    CHECK_EQ_STR(test, next_kit_start_again(), "started");
    CHECK(test, next_kit_runs(file_b(2)));
    CHECK_EQ_I64(test, next_kit_look(LOOK), ROOTSWAP_NOTHING);
    CHECK(test, answer_is(ROOTANSWER_KEPT, 2, 0) && names(file_b(2)));
}

CTEST_SUITE("next",
            {"the_first_application_is_kept_at_once", t_the_first_application_is_kept_at_once},
            {"the_new_one_is_kept_after_sixty_seconds", t_the_new_one_is_kept_after_sixty_seconds},
            {"another_order_waits_sixty_seconds", t_another_order_waits_sixty_seconds},
            {"the_way_back_does_not_wait", t_the_way_back_does_not_wait},
            {"the_way_back_ends_the_wait_for_ready", t_the_way_back_ends_the_wait_for_ready},
            {"a_failed_one_is_answered_and_not_tried_again", t_a_failed_one_is_answered_and_not_tried_again},
            {"after_two_ends_the_order_is_refused", t_after_two_ends_the_order_is_refused},
            {"an_answer_that_cannot_be_written_stops_the_exchange", t_an_answer_that_cannot_be_written_stops_the_exchange},
            {"a_file_that_is_gone_gives_way_to_the_order", t_a_file_that_is_gone_gives_way_to_the_order})
