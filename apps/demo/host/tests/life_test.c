#include <stdio.h>
#include <string.h>

#include "apps/demo/file/demo_a_so_bytes.h"
#include "apps/demo/file/demo_other_so_bytes.h"
#include "apps/demo/host/tests/life.h"
#include "apps/demo/host/tests/order_kit.h"
#include "ctest/ctest.h"

static life_answer answer;

static void t_a_real_process_serves_from_the_ordered_file(ctest_t *test) {
    order_kit_file file = {.bytes = demo_a_so_bytes, .size = demo_a_so_bytes_len, .number = 7};
    CHECK(test, order_kit_give(file));
    CHECK(test, life_start() && life_serves());
    CHECK(test, strstr(life_words(), "demo_host: order 7, application app-") != NULL);
    CHECK(test, life_ask(life_hello, &answer));
    CHECK(test, strncmp(answer.text, "HTTP/1.1 200 ", 13) == 0 && strstr(answer.text, "\"0.1.0\"") != NULL);
    CHECK_EQ_I64(test, life_stop(), 0);
    fputs(life_words(), stderr);
}

static void t_a_real_process_with_a_refused_file_ends_with_the_sentence(ctest_t *test) {
    order_kit_file other = {.bytes = demo_other_so_bytes, .size = demo_other_so_bytes_len, .number = 8};
    CHECK(test, order_kit_give(other));
    CHECK(test, life_start());
    CHECK_EQ_I64(test, life_ended(), 1);
    CHECK_EQ_STR(test, life_words(), "demo_host: the application is refused: it was built for the boundary 2, this program has 1\n");
}

CTEST_SUITE("life", {"a_real_process_serves_from_the_ordered_file", t_a_real_process_serves_from_the_ordered_file},
            {"a_real_process_with_a_refused_file_ends_with_the_sentence", t_a_real_process_with_a_refused_file_ends_with_the_sentence})
