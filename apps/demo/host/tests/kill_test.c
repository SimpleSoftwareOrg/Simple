#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>

#include "apps/demo/file/demo_a_so_bytes.h"
#include "apps/demo/file/demo_b_so_bytes.h"
#include "apps/demo/host/tests/life.h"
#include "apps/demo/host/tests/order_kit.h"
#include "apps/demo/host/tests/steps.h"
#include "ctest/ctest.h"

extern int usleep(unsigned int micros);

enum { SHARES = 16, ASKED_MOST = 200, AFTER_EXCHANGE = 24, STEPS_LEAST = 60, POINTS_MOST = 1000, RANDOM_KILLS = 4, SHOWN = 160 };
enum { RANDOM_CALLS = 1500, RANDOM_US = 400000, SPREAD = 1327217885, PAUSE_US = 2000, NOTHING_TWICE = 1 };

typedef struct client_seen {
    uint32_t asked;
    uint32_t twice;
    bool acked[ASKED_MOST];
} client_seen;

static client_seen *seen;
static pid_t client;
static life_answer answer;
static char problem[SHOWN];

static uint32_t times(const char *text, const char *word) {
    uint32_t found = 0;
    for (const char *place = strstr(text, word); place != NULL; place = strstr(place + 1, word)) found++;
    return found;
}

static void ask_without_end(void) {
    for (uint32_t index = 0; index < ASKED_MOST; index++) {
        bool whole;
        seen->asked = index + 1u;
        whole = life_ask(life_counter("add", index + 1u), &answer);
        if (times(answer.text, "HTTP/1.1 ") > NOTHING_TWICE) seen->twice++;
        seen->acked[index] = whole && strstr(answer.text, " is now 1 (changed by 1)") != NULL;
        if (!whole && index > 0 && seen->acked[index - 1u]) break;
        if (!whole) (void)usleep(PAUSE_US);
    }
    _exit(0);
}

static bool client_begins(void) {
    memset(seen, 0, sizeof *seen);
    client = fork();
    if (client == 0) ask_without_end();
    return client > 0;
}

static bool client_ends(void) {
    return waitpid(client, NULL, 0) == client;
}

static bool lay_the_first(void) {
    order_kit_file one = {.bytes = demo_a_so_bytes, .size = demo_a_so_bytes_len, .number = 1};
    order_kit_file two = {.bytes = demo_b_so_bytes, .size = demo_b_so_bytes_len, .number = 2};
    void *shared = mmap(NULL, sizeof *seen, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
    if (shared == MAP_FAILED || !order_kit_give(one) || !life_start() || !life_serves()) return false;
    seen = shared;
    if (!life_ask(life_hello, &answer) || life_stop() != 0) return false;
    return life_save() && order_kit_give(two);
}

static bool is_wrong(const char *what, uint32_t which) {
    (void)snprintf(problem, sizeof problem, "%s %u", what, which);
    return false;
}

static bool counter_is_right(uint32_t index) {
    if (!life_ask(life_counter("show", index + 1u), &answer)) return is_wrong("no answer about request", index);
    if (strstr(answer.text, " is 1.") != NULL) return true;
    if (seen->acked[index]) return is_wrong("lost was request", index);
    return strstr(answer.text, " is 0.") != NULL || is_wrong("taken twice was request", index);
}

static bool all_requests_are_right(void) {
    for (uint32_t index = 0; index < seen->asked; index++) {
        if (!counter_is_right(index)) return false;
    }
    return seen->twice == 0 || is_wrong("answered twice were requests", seen->twice);
}

static bool one_of_the_two_answers(void) {
    if (!life_ask(life_hello, &answer)) return false;
    return strstr(answer.text, "\"0.1.0\"") != NULL || strstr(answer.text, "\"0.2.0\"") != NULL;
}

static bool it_holds_after_a_start(void) {
    if (!life_start() || !life_serves()) return is_wrong("it did not start again", 0);
    if (!one_of_the_two_answers()) return is_wrong("none of the two answers", 0);
    if (!all_requests_are_right()) return false;
    if (!life_said("exchanged; requests waited")) return is_wrong("the order was not carried out in the end", 0);
    if (!all_requests_are_right()) return false;
    life_kill();
    return true;
}

static const char *killed_at(steps_order order, steps_seen *steps) {
    int32_t process;
    (void)snprintf(problem, sizeof problem, "right");
    if (!life_restore()) return "the files before were not laid out";
    process = life_start_traced();
    if (process < 0 || !client_begins()) return "it did not start";
    *steps = steps_follow(process, order);
    if (!steps->ended || !client_ends()) return "it was not followed to its end";
    if (!it_holds_after_a_start()) return problem;
    return problem;
}

static void check_share(ctest_t *test, uint32_t share) {
    steps_seen steps = {.killed = true};
    uint32_t point = share + 1u;
    CHECK(test, lay_the_first());
    while (steps.killed && point < POINTS_MOST) {
        char told[SHOWN * 2];
        char wanted[SHOWN];
        const char *found = killed_at((steps_order){.kill_at = point, .after_exchange = AFTER_EXCHANGE}, &steps);
        (void)snprintf(told, sizeof told, "step %u: %s", point, found);
        (void)snprintf(wanted, sizeof wanted, "step %u: right", point);
        CHECK_EQ_STR(test, told, wanted);
        point += SHARES;
    }
    CHECK(test, steps.calls > STEPS_LEAST && !steps.killed);
}

static uint32_t drawn(uint32_t seed, uint32_t most) {
    return (seed * (uint32_t)SPREAD ^ seed << 7) % most + 1u;
}

static void t_a_kill_at_a_random_call(ctest_t *test) {
    CHECK(test, lay_the_first());
    for (uint32_t seed = 1; seed <= RANDOM_KILLS; seed++) {
        steps_seen steps = {.calls = 0};
        steps_order order = {.kill_at = drawn(seed, RANDOM_CALLS), .after_exchange = AFTER_EXCHANGE, .every_call = true};
        CHECK_EQ_STR(test, killed_at(order, &steps), "right");
    }
}

static void t_a_kill_at_a_random_moment(ctest_t *test) {
    CHECK(test, lay_the_first());
    for (uint32_t seed = 1; seed <= RANDOM_KILLS; seed++) {
        (void)snprintf(problem, sizeof problem, "right");
        CHECK(test, life_restore() && life_start() && client_begins());
        (void)usleep(drawn(seed + RANDOM_KILLS, RANDOM_US));
        life_kill();
        CHECK(test, client_ends());
        CHECK(test, it_holds_after_a_start());
        CHECK_EQ_STR(test, problem, "right");
    }
}

static void t_two_kills_and_the_first_one_stays(ctest_t *test) {
    CHECK(test, lay_the_first());
    CHECK(test, life_start() && life_said("exchanged; requests waited"));
    life_kill();
    CHECK(test, life_start() && life_said("exchanged; requests waited"));
    life_kill();
    CHECK(test, life_start() && life_said("the program ended twice with this application"));
    CHECK(test, life_ask(life_hello, &answer) && strstr(answer.text, "\"0.1.0\"") != NULL);
    CHECK_EQ_I64(test, life_stop(), 0);
}

static void t_steps_00(ctest_t *test) { check_share(test, 0); }
static void t_steps_01(ctest_t *test) { check_share(test, 1); }
static void t_steps_02(ctest_t *test) { check_share(test, 2); }
static void t_steps_03(ctest_t *test) { check_share(test, 3); }
static void t_steps_04(ctest_t *test) { check_share(test, 4); }
static void t_steps_05(ctest_t *test) { check_share(test, 5); }
static void t_steps_06(ctest_t *test) { check_share(test, 6); }
static void t_steps_07(ctest_t *test) { check_share(test, 7); }
static void t_steps_08(ctest_t *test) { check_share(test, 8); }
static void t_steps_09(ctest_t *test) { check_share(test, 9); }
static void t_steps_10(ctest_t *test) { check_share(test, 10); }
static void t_steps_11(ctest_t *test) { check_share(test, 11); }
static void t_steps_12(ctest_t *test) { check_share(test, 12); }
static void t_steps_13(ctest_t *test) { check_share(test, 13); }
static void t_steps_14(ctest_t *test) { check_share(test, 14); }
static void t_steps_15(ctest_t *test) { check_share(test, 15); }

CTEST_SUITE("kill",
            {"a_kill_at_a_random_call", t_a_kill_at_a_random_call},
            {"a_kill_at_a_random_moment", t_a_kill_at_a_random_moment},
            {"two_kills_and_the_first_one_stays", t_two_kills_and_the_first_one_stays},
            {"steps_00", t_steps_00}, {"steps_01", t_steps_01}, {"steps_02", t_steps_02}, {"steps_03", t_steps_03},
            {"steps_04", t_steps_04}, {"steps_05", t_steps_05}, {"steps_06", t_steps_06}, {"steps_07", t_steps_07},
            {"steps_08", t_steps_08}, {"steps_09", t_steps_09}, {"steps_10", t_steps_10}, {"steps_11", t_steps_11},
            {"steps_12", t_steps_12}, {"steps_13", t_steps_13}, {"steps_14", t_steps_14}, {"steps_15", t_steps_15})
