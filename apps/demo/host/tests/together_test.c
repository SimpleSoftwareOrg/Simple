#include <string.h>
#include <time.h>

#include "apps/demo/file/demo_a_so_bytes.h"
#include "apps/demo/file/demo_b_so_bytes.h"
#include "apps/demo/host/tests/life.h"
#include "apps/demo/host/tests/order_kit.h"
#include "ctest/ctest.h"

extern int usleep(unsigned int micros);

enum { AT_ONCE = 4, NS_PER_MS = 1000000, MS_PER_S = 1000, SOON_MS = 900, ROUNDS_MOST = 4000, PAUSE_US = 1000 };

static life_answer answer;

static uint64_t now_ms(void) {
    struct timespec now;
    if (timespec_get(&now, TIME_UTC) != TIME_UTC) return 0;
    return (uint64_t)now.tv_sec * MS_PER_S + (uint64_t)now.tv_nsec / NS_PER_MS;
}

static bool four_changes_are_answered_soon(void) {
    int32_t clients[AT_ONCE];
    uint64_t began = now_ms();
    uint32_t good = 0;
    for (uint32_t index = 0; index < AT_ONCE; index++) clients[index] = life_send(life_counter("add", index + 1u));
    for (uint32_t index = 0; index < AT_ONCE; index++) good += life_answer_of(clients[index], &answer) && strstr(answer.text, " is now ") != NULL;
    return good == AT_ONCE && now_ms() - began < SOON_MS;
}

static bool answered_by_b(void) {
    for (uint32_t round = 0; round < ROUNDS_MOST; round++) {
        if (!life_ask(life_hello, &answer)) return false;
        if (strstr(answer.text, "\"0.2.0\"") != NULL) return true;
        (void)usleep(PAUSE_US);
    }
    return false;
}

static void t_a_caller_known_before_the_exchange_waits_for_nobody(ctest_t *test) {
    order_kit_file one = {.bytes = demo_a_so_bytes, .size = demo_a_so_bytes_len, .number = 1};
    order_kit_file two = {.bytes = demo_b_so_bytes, .size = demo_b_so_bytes_len, .number = 2};
    CHECK(test, order_kit_give(one) && life_start() && life_serves());
    CHECK(test, four_changes_are_answered_soon());
    CHECK(test, order_kit_give(two) && answered_by_b());
    CHECK(test, four_changes_are_answered_soon());
    CHECK(test, four_changes_are_answered_soon());
    CHECK_EQ_I64(test, life_stop(), 0);
}

static void t_a_caller_first_seen_after_the_exchange_waits_for_nobody(ctest_t *test) {
    order_kit_file one = {.bytes = demo_a_so_bytes, .size = demo_a_so_bytes_len, .number = 1};
    order_kit_file two = {.bytes = demo_b_so_bytes, .size = demo_b_so_bytes_len, .number = 2};
    CHECK(test, order_kit_give(one) && life_start() && life_serves());
    CHECK(test, order_kit_give(two) && life_said("exchanged; requests waited"));
    CHECK(test, four_changes_are_answered_soon());
    CHECK(test, four_changes_are_answered_soon() && answered_by_b());
    CHECK_EQ_I64(test, life_stop(), 0);
}

CTEST_SUITE("together",
            {"a_caller_known_before_the_exchange_waits_for_nobody", t_a_caller_known_before_the_exchange_waits_for_nobody},
            {"a_caller_first_seen_after_the_exchange_waits_for_nobody", t_a_caller_first_seen_after_the_exchange_waits_for_nobody})
