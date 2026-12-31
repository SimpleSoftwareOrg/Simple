#include <string.h>
#include <unistd.h>

#include "apps/demo/file/demo_a_so_bytes.h"
#include "apps/demo/file/demo_b_so_bytes.h"
#include "apps/demo/host/tests/life.h"
#include "apps/demo/host/tests/order_kit.h"
#include "apps/demo/host/tests/steps.h"
#include "ctest/ctest.h"

enum { AT_ONCE = 4 };

static life_answer answer;
static steps_owed *owed;

static bool four_changes_are_answered(void) {
    int32_t clients[AT_ONCE];
    uint32_t good = 0;
    for (uint32_t index = 0; index < AT_ONCE; index++) clients[index] = life_send(life_counter("add", index + 1u));
    owed->asked += AT_ONCE;
    owed->counting = true;
    for (uint32_t index = 0; index < AT_ONCE; index++) good += life_answer_of(clients[index], &answer) && strstr(answer.text, " is now ") != NULL;
    owed->counting = false;
    return good == AT_ONCE;
}

static bool answered_by(const char *version) {
    const bool answered = life_ask(life_hello, &answer);
    owed->asked++;
    return answered && strstr(answer.text, version) != NULL;
}

static bool is_exchanged(void) {
    const order_kit_file two = {.bytes = demo_b_so_bytes, .size = demo_b_so_bytes_len, .number = 2};
    return order_kit_give(two) && life_said("exchanged; requests waited");
}

static bool known_before(void) {
    return life_serves() && four_changes_are_answered() && is_exchanged() && answered_by("\"0.2.0\"") && four_changes_are_answered() &&
           four_changes_are_answered();
}

static bool first_seen_after(void) {
    return life_serves() && is_exchanged() && four_changes_are_answered() && four_changes_are_answered() && answered_by("\"0.2.0\"");
}

static bool begins(void) {
    const order_kit_file one = {.bytes = demo_a_so_bytes, .size = demo_a_so_bytes_len, .number = 1};
    if (!order_kit_give(one)) return false;
    owed = order_kit_shared("owed", sizeof *owed);
    return owed != NULL && steps_begin(life_start_traced());
}

static void check_that_nobody_waits(ctest_t *test, bool before) {
    const int32_t itself = getpid();
    int32_t client;
    CHECK(test, begins());
    client = fork();
    if (client == 0) {
        life_ends_with(itself);
        _exit((before ? known_before() : first_seen_after()) ? 0 : 1);
    }
    CHECK(test, client > 0 && steps_until_over(client, owed) && steps_let_go());
    CHECK_EQ_I64(test, owed->code, 0);
    CHECK_EQ_U64(test, owed->answered, owed->asked);
    CHECK_EQ_U64(test, owed->rested, 0);
    CHECK_EQ_I64(test, life_stop(), 0);
}

static void t_a_caller_known_before_the_exchange_waits_for_nobody(ctest_t *test) {
    check_that_nobody_waits(test, true);
}

static void t_a_caller_first_seen_after_the_exchange_waits_for_nobody(ctest_t *test) {
    check_that_nobody_waits(test, false);
}

CTEST_SUITE("together",
            {"a_caller_known_before_the_exchange_waits_for_nobody", t_a_caller_known_before_the_exchange_waits_for_nobody},
            {"a_caller_first_seen_after_the_exchange_waits_for_nobody", t_a_caller_first_seen_after_the_exchange_waits_for_nobody})
