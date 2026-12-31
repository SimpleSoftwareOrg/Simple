#include <stdio.h>
#include <string.h>

#include "apps/demo/file/demo_a_so_bytes.h"
#include "apps/demo/file/demo_b_so_bytes.h"
#include "apps/demo/host/tests/life.h"
#include "apps/demo/host/tests/order_kit.h"
#include "ctest/ctest.h"

enum { CLIENTS = 6, ROUNDS_AFTER = 20, EXCHANGES = 4 };

typedef struct traffic {
    uint32_t asked;
    uint32_t from_a;
    uint32_t from_b;
    uint32_t a_after_b;
} traffic;

static life_answer answer;
static traffic seen;

static void count_answer(bool whole) {
    bool good = whole && strncmp(answer.text, "HTTP/1.1 200 ", 13) == 0;
    if (good && strstr(answer.text, "\"0.1.0\"") != NULL) {
        seen.from_a++;
        if (seen.from_b > 0) seen.a_after_b++;
    }
    if (good && strstr(answer.text, "\"0.2.0\"") != NULL) seen.from_b++;
}

static bool one_round(void) {
    int32_t clients[CLIENTS];
    for (uint32_t index = 0; index < CLIENTS; index++) clients[index] = life_send(life_hello);
    for (uint32_t index = 0; index < CLIENTS; index++) count_answer(life_answer_of(clients[index], &answer));
    seen.asked += CLIENTS;
    return seen.from_a + seen.from_b == seen.asked;
}

static bool rounds(uint32_t count) {
    for (uint32_t round = 0; round < count; round++) {
        if (!one_round()) return false;
    }
    return true;
}

static bool rounds_until_b(void) {
    while (seen.from_b == 0) {
        if (!one_round()) return false;
    }
    return true;
}

static bool answered_by_b(int32_t client) {
    return life_answer_of(client, &answer) && strstr(answer.text, "\"0.2.0\"") != NULL;
}

static bool serves_rounds(void) {
    return life_start() && life_serves() && rounds(ROUNDS_AFTER);
}

static void t_an_exchange_under_traffic_loses_nothing(ctest_t *test) {
    order_kit_file one = {.bytes = demo_a_so_bytes, .size = demo_a_so_bytes_len, .number = 1};
    order_kit_file two = {.bytes = demo_b_so_bytes, .size = demo_b_so_bytes_len, .number = 2};
    int32_t slow;
    CHECK(test, order_kit_give(one));
    CHECK(test, serves_rounds());
    slow = life_send_half(life_hello);
    CHECK(test, slow >= 0 && order_kit_give(two));
    CHECK(test, rounds_until_b() && rounds(ROUNDS_AFTER));
    CHECK(test, life_send_rest(slow) && answered_by_b(slow));
    CHECK_EQ_U64(test, seen.from_a + seen.from_b, seen.asked);
    CHECK_EQ_U64(test, seen.a_after_b, 0);
    CHECK_EQ_I64(test, life_stop(), 0);
    fprintf(stderr, "asked %u, a %u, b %u\n%s", seen.asked, seen.from_a, seen.from_b, life_words());
}

static bool answers(order_kit_file wanted, const char *version) {
    if (!order_kit_give(wanted) || !life_said_times("exchanged; ", wanted.number - 1u)) return false;
    return life_ask(life_hello, &answer) && strstr(answer.text, version) != NULL;
}

static void t_the_program_exchanges_again_and_again(ctest_t *test) {
    order_kit_file one = {.bytes = demo_a_so_bytes, .size = demo_a_so_bytes_len, .number = 1};
    order_kit_file two = {.bytes = demo_b_so_bytes, .size = demo_b_so_bytes_len, .number = 1};
    CHECK(test, order_kit_give(one));
    CHECK(test, life_start() && life_serves());
    for (uint32_t number = 2; number <= EXCHANGES; number += 2u) {
        two.number = number;
        one.number = number + 1u;
        CHECK(test, answers(two, "\"0.2.0\"") && answers(one, "\"0.1.0\""));
    }
    CHECK_EQ_I64(test, life_stop(), 0);
    CHECK(test, strstr(life_words(), "stays loaded") == NULL && strstr(life_words(), "refused") == NULL);
    CHECK(test, strstr(life_words(), "the stack was used deeper") == NULL);
}

CTEST_SUITE("swap", {"the_program_exchanges_again_and_again", t_the_program_exchanges_again_and_again},
            {"an_exchange_under_traffic_loses_nothing", t_an_exchange_under_traffic_loses_nothing})
