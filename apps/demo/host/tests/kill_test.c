#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>

#include "apps/demo/file/demo_a_so_bytes.h"
#include "apps/demo/file/demo_b_so_bytes.h"
#include "apps/demo/file/demo_more_so_bytes.h"
#include "apps/demo/host/tests/life.h"
#include "apps/demo/host/tests/order_kit.h"
#include "apps/demo/host/tests/steps.h"
#include "ctest/ctest.h"

extern int usleep(unsigned int micros);

enum { SHARES = 24, COUNTERS = 64, ASKED_MOST = 20000, AFTER_EXCHANGE = 24, FILES_BEFORE = 2, STEPS_LEAST = 40, POINTS_MOST = 1000 };
enum { SHOWN = 160, PATH_BYTES = 2000, NOTE_BYTES = 1024 };
enum { RANDOM_KILLS = 4, RANDOM_CALLS = 1500, READING_CALLS = 60, RANDOM_US = 400000, SPREAD = 1327217885, PAUSE_US = 1000, ANSWER_ONCE = 1, DECIMAL = 10 };

typedef struct client_seen {
    volatile bool over;
    uint32_t asked;
    uint32_t twice;
    uint32_t sent[COUNTERS];
    uint32_t acked[COUNTERS];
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

static void ask_once(void) {
    uint32_t index = seen->asked % COUNTERS;
    int32_t connection = life_send(life_counter("add", index + 1u));
    if (connection < 0) {
        (void)usleep(PAUSE_US);
        return;
    }
    seen->asked++;
    seen->sent[index]++;
    if (life_answer_of(connection, &answer) && strstr(answer.text, "(changed by 1)") != NULL) seen->acked[index]++;
    if (times(answer.text, "HTTP/1.1 ") > ANSWER_ONCE) seen->twice++;
}

static void ask_until_over(void) {
    while (!seen->over && seen->asked < ASKED_MOST) ask_once();
    _exit(0);
}

static bool client_begins(void) {
    memset(seen, 0, sizeof *seen);
    client = fork();
    if (client == 0) ask_until_over();
    return client > 0;
}

static bool client_ends(void) {
    seen->over = true;
    return waitpid(client, NULL, 0) == client;
}

static bool share_seen(void) {
    static const client_seen nothing = {.over = false};
    static char path[PATH_BYTES];
    int32_t file;
    void *shared;
    (void)snprintf(path, sizeof path, "%s/seen", order_kit_folder);
    if (!order_kit_put("seen", &nothing, sizeof nothing)) return false;
    file = open(path, O_RDWR);
    if (file < 0) return false;
    shared = mmap(NULL, sizeof *seen, PROT_READ | PROT_WRITE, MAP_SHARED, file, 0);
    (void)close(file);
    if (shared == MAP_FAILED) return false;
    seen = shared;
    return true;
}

static bool lay_two(order_kit_file two) {
    order_kit_file one = {.bytes = demo_a_so_bytes, .size = demo_a_so_bytes_len, .number = 1};
    if (!order_kit_give(one) || !share_seen() || !life_start() || !life_serves()) return false;
    if (!life_ask(life_hello, &answer) || life_stop() != 0) return false;
    return life_save() && order_kit_give(two);
}

static bool lay_one_with_a_system_more(void) {
    return lay_two((order_kit_file){.bytes = demo_more_so_bytes, .size = demo_more_so_bytes_len, .number = 2});
}

static bool is_wrong(const char *what, uint32_t which) {
    (void)snprintf(problem, sizeof problem, "%s %u", what, which);
    return false;
}

static bool counter_is_right(uint32_t index) {
    const char *value;
    uint32_t total;
    if (!life_ask(life_counter("show", index + 1u), &answer)) return is_wrong("no answer about counter", index);
    value = strstr(answer.text, " is ");
    if (value == NULL) return is_wrong("no total of counter", index);
    total = (uint32_t)strtoul(value + strlen(" is "), NULL, DECIMAL);
    if (total < seen->acked[index]) return is_wrong("a request is lost of counter", index);
    return total <= seen->sent[index] || is_wrong("a request is taken twice of counter", index);
}

static bool all_requests_are_right(void) {
    for (uint32_t index = 0; index < COUNTERS && index < seen->asked; index++) {
        if (!counter_is_right(index)) return false;
    }
    return seen->twice == 0 || is_wrong("answered twice were requests", seen->twice);
}

static bool one_of_the_two_answers(void) {
    if (!life_ask(life_hello, &answer)) return false;
    return strstr(answer.text, "\"0.1.0\"") != NULL || strstr(answer.text, "\"0.2.0\"") != NULL;
}

static bool the_order_is_carried_out(void) {
    if (strstr(life_words(), "the ordered one goes on") != NULL) return true;
    return life_said("exchanged; requests waited");
}

static bool stopped_in_the_exchange(void) {
    static char text[NOTE_BYTES];
    static char path[PATH_BYTES];
    size_t length = 0;
    FILE *file;
    (void)snprintf(path, sizeof path, "%s/data/application", order_kit_folder);
    file = fopen(path, "rb");
    if (file == NULL) return false;
    length = fread(text, 1, sizeof text - 1u, file);
    (void)fclose(file);
    text[length] = '\0';
    return strstr(text, "\nbegun none\n") == NULL;
}

static bool it_holds_after_a_start(void) {
    bool put_back = stopped_in_the_exchange();
    if (!life_start() || !life_serves()) return is_wrong("it did not start again", 0);
    if (put_back && strstr(life_words(), "newer build") != NULL) return is_wrong("the old one found what the new one wrote", 0);
    if (!one_of_the_two_answers()) return is_wrong("none of the two answers", 0);
    if (!all_requests_are_right()) return false;
    if (!the_order_is_carried_out()) return is_wrong("the order was not carried out in the end", 0);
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
    return it_holds_after_a_start() ? "right" : problem;
}

static void check_share(ctest_t *test, uint32_t share) {
    steps_seen steps = {.killed = true};
    uint32_t point = share + 1u;
    CHECK(test, lay_one_with_a_system_more());
    while (steps.killed && point < POINTS_MOST) {
        static char told[SHOWN * 2];
        static char wanted[SHOWN];
        const steps_order order = {.kill_at = point, .after_exchange = AFTER_EXCHANGE, .files_before = FILES_BEFORE, .from_its_opening = true};
        const char *found = killed_at(order, &steps);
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
    CHECK(test, lay_one_with_a_system_more());
    for (uint32_t seed = 1; seed <= RANDOM_KILLS; seed++) {
        steps_seen steps = {.calls = 0};
        steps_order order = {.kill_at = drawn(seed, RANDOM_CALLS), .after_exchange = AFTER_EXCHANGE, .every_call = true};
        CHECK_EQ_STR(test, killed_at(order, &steps), "right");
    }
}

static void t_a_kill_while_the_file_is_read(ctest_t *test) {
    CHECK(test, lay_one_with_a_system_more());
    for (uint32_t seed = 1; seed <= RANDOM_KILLS; seed++) {
        steps_seen steps = {.calls = 0};
        steps_order order = {.kill_at = drawn(seed, READING_CALLS), .after_exchange = AFTER_EXCHANGE, .files_before = FILES_BEFORE, .every_call = true};
        CHECK_EQ_STR(test, killed_at(order, &steps), "right");
    }
}

static void t_a_kill_at_a_random_moment(ctest_t *test) {
    CHECK(test, lay_one_with_a_system_more());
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

static bool the_first_one_answers(void) {
    return life_serves() && life_ask(life_hello, &answer) && strstr(answer.text, "\"0.1.0\"") != NULL;
}

static void t_two_kills_and_the_first_one_stays(ctest_t *test) {
    CHECK(test, lay_two((order_kit_file){.bytes = demo_b_so_bytes, .size = demo_b_so_bytes_len, .number = 2}));
    CHECK(test, life_start() && life_said("exchanged; requests waited"));
    life_kill();
    CHECK(test, life_start() && life_said("exchanged; requests waited"));
    life_kill();
    CHECK(test, life_start() && life_said("the program ended twice with this application") && the_first_one_answers());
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
static void t_steps_16(ctest_t *test) { check_share(test, 16); }
static void t_steps_17(ctest_t *test) { check_share(test, 17); }
static void t_steps_18(ctest_t *test) { check_share(test, 18); }
static void t_steps_19(ctest_t *test) { check_share(test, 19); }
static void t_steps_20(ctest_t *test) { check_share(test, 20); }
static void t_steps_21(ctest_t *test) { check_share(test, 21); }
static void t_steps_22(ctest_t *test) { check_share(test, 22); }
static void t_steps_23(ctest_t *test) { check_share(test, 23); }

CTEST_SUITE("kill",
            {"a_kill_at_a_random_call", t_a_kill_at_a_random_call},
            {"a_kill_while_the_file_is_read", t_a_kill_while_the_file_is_read},
            {"a_kill_at_a_random_moment", t_a_kill_at_a_random_moment},
            {"two_kills_and_the_first_one_stays", t_two_kills_and_the_first_one_stays},
            {"steps_00", t_steps_00}, {"steps_01", t_steps_01}, {"steps_02", t_steps_02}, {"steps_03", t_steps_03},
            {"steps_04", t_steps_04}, {"steps_05", t_steps_05}, {"steps_06", t_steps_06}, {"steps_07", t_steps_07},
            {"steps_08", t_steps_08}, {"steps_09", t_steps_09}, {"steps_10", t_steps_10}, {"steps_11", t_steps_11},
            {"steps_12", t_steps_12}, {"steps_13", t_steps_13}, {"steps_14", t_steps_14}, {"steps_15", t_steps_15},
            {"steps_16", t_steps_16}, {"steps_17", t_steps_17}, {"steps_18", t_steps_18}, {"steps_19", t_steps_19},
            {"steps_20", t_steps_20}, {"steps_21", t_steps_21}, {"steps_22", t_steps_22}, {"steps_23", t_steps_23})
