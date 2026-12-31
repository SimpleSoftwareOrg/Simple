#include <fcntl.h>
#include <sched.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

#include "apps/demo/file/demo_a_so_bytes.h"
#include "apps/demo/file/demo_late_so_bytes.h"
#include "apps/demo/file/demo_more_so_bytes.h"
#include "apps/demo/host/tests/harm_kit.h"
#include "apps/demo/host/tests/life.h"
#include "apps/demo/host/tests/order_kit.h"
#include "lib/base/core/narrow.h"
#include "lib/drv/rootsetup/rootsetup.h"

enum { COUNTERS = 64, ASKED_MOST = 20000, PATH_BYTES = 2000, NOTE_BYTES = 1024 };
enum { STEPS_A_REQUEST = 72, NEWS_BYTES = 256 };
enum { SPREAD = 1327217885, ANSWER_ONCE = 1, DECIMAL = 10 };

typedef struct client_seen {
    volatile bool over;
    volatile bool paced;
    volatile uint32_t steps;
    uint32_t asked;
    uint32_t twice;
    uint32_t sent[COUNTERS];
    uint32_t acked[COUNTERS];
} client_seen;

static client_seen *seen;
static pid_t client;
static int32_t of_steps[2];
static int32_t of_answers[2];
static life_answer answer;
static char problem[HARM_SHOWN];

static uint32_t times(const char *text, const char *word) {
    uint32_t found = 0;
    for (const char *place = strstr(text, word); place != NULL; place = strstr(place + 1, word)) found++;
    return found;
}

static bool it_rested(void) {
    char news[NEWS_BYTES];
    const ssize_t taken = read(of_steps[0], news, sizeof news);
    return taken <= 0 || memchr(news, STEPS_TOLD_REST, (size_t)taken) != NULL;
}

static void wait_to_be_heard(void) {
    bool goes_on = !seen->paced;
    if (goes_on && sched_yield() != 0) _exit(1);
    while (!goes_on) goes_on = it_rested();
}

static void ask_once(void) {
    uint32_t index = seen->asked % COUNTERS;
    int32_t connection = life_send(life_counter("add", index + 1u));
    if (connection < 0) {
        wait_to_be_heard();
        return;
    }
    seen->asked++;
    seen->sent[index]++;
    if (life_answer_of(connection, &answer) && strstr(answer.text, "(changed by 1)") != NULL) seen->acked[index]++;
    if (times(answer.text, "HTTP/1.1 ") > ANSWER_ONCE) seen->twice++;
    if (write(of_answers[1], "a", 1) != 1) _exit(1);
}

static void wait_for_steps(void) {
    if (seen->steps == 0) return;
    while (!seen->over && seen->steps / STEPS_A_REQUEST < seen->asked) {
        if (it_rested()) return;
    }
}

static void ask_until_over(void) {
    while (!seen->over && seen->asked < ASKED_MOST) {
        wait_for_steps();
        ask_once();
    }
    _exit(0);
}

static bool never_waits(int32_t descriptor) {
    return fcntl(descriptor, F_SETFL, O_NONBLOCK) == 0;
}

bool harm_client_begins(void) {
    const pid_t test = getpid();
    memset(seen, 0, sizeof *seen);
    if (pipe(of_steps) != 0 || pipe(of_answers) != 0 || !never_waits(of_steps[1])) return false;
    client = fork();
    if (client == 0) {
        life_ends_with(test);
        if (close(of_steps[1]) == 0) ask_until_over();
        _exit(1);
    }
    return client > 0 && close(of_answers[1]) == 0;
}

bool harm_client_answers(uint32_t times_answered) {
    char news;
    while (times_answered > 0) {
        if (read(of_answers[0], &news, 1) != 1) return false;
        times_answered--;
    }
    return true;
}

bool harm_client_ends(void) {
    seen->over = true;
    if (close(of_steps[1]) != 0 || close(of_answers[0]) != 0) return false;
    return waitpid(client, NULL, 0) == client && close(of_steps[0]) == 0;
}

static bool share_seen(void) {
    seen = order_kit_shared("seen", sizeof *seen);
    return seen != NULL;
}

bool harm_lay(order_kit_file two) {
    order_kit_file one = {.bytes = demo_a_so_bytes, .size = demo_a_so_bytes_len, .number = 1};
    if (!order_kit_give(one) || !share_seen() || !life_start() || !life_serves()) return false;
    if (!life_ask(life_hello, &answer) || life_stop() != 0) return false;
    return life_save() && order_kit_give(two);
}

bool harm_lay_late(void) {
    return harm_lay((order_kit_file){.bytes = demo_late_so_bytes, .size = demo_late_so_bytes_len, .number = 2});
}

bool harm_lay_more(void) {
    return harm_lay((order_kit_file){.bytes = demo_more_so_bytes, .size = demo_more_so_bytes_len, .number = 2});
}

bool harm_lay_settled(void) {
    if (!harm_lay_more() || !life_start() || !life_said("exchanged; requests waited")) return false;
    if (!life_ask(life_counter("add", COUNTERS + 1u), &answer) || life_stop() != 0) return false;
    return strstr(life_words(), "newer build") == NULL && life_save();
}

static bool lay_for(const harm_share *share) {
    if (share->settled) return harm_lay_settled();
    return share->gives_way ? harm_lay_late() : harm_lay_more();
}

static bool is_wrong(const char *what, uint32_t which) {
    (void)snprintf(problem, sizeof problem, "%s %u", what, which);
    return false;
}

static bool is_silent(void) {
    const char *words = life_words();
    const size_t length = strlen(words);
    const size_t most = sizeof problem / 2u;
    (void)snprintf(problem, sizeof problem, "it did not start again: %s", length > most ? words + (length - most) : words);
    return false;
}

static bool counter_is_right(uint32_t index) {
    const char *value;
    uint32_t total;
    if (!life_ask(life_counter("show", index + 1u), &answer)) return is_wrong("no answer about counter", index);
    value = strstr(answer.text, " is ");
    if (value == NULL) return is_wrong("no total of counter", index);
    total = core_at_most_u32(strtoul(value + strlen(" is "), NULL, DECIMAL), UINT32_MAX);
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

static bool the_new_one_answers(void) {
    return life_ask(life_hello, &answer) && strstr(answer.text, "\"0.2.0\"") != NULL;
}

static bool the_order_is_carried_out(void) {
    if (the_new_one_answers()) return true;
    if (strstr(life_words(), "the ordered one goes on") != NULL) return true;
    return life_said("exchanged; requests waited");
}

static const char *answer_file(void) {
    static char text[NOTE_BYTES];
    static char path[PATH_BYTES];
    size_t length = 0;
    FILE *file;
    (void)snprintf(path, sizeof path, "%s/data/application", order_kit_folder);
    file = fopen(path, "rb");
    if (file == NULL) return "";
    length = fread(text, 1, sizeof text - 1u, file);
    (void)fclose(file);
    text[length] = '\0';
    return text;
}

static bool stopped_in_the_exchange(void) {
    return strstr(answer_file(), "\nbegun ") != NULL && strstr(answer_file(), "\nbegun none\n") == NULL;
}

static bool is_carried_out(bool wanted) {
    if (!wanted) return true;
    if (!the_order_is_carried_out()) return is_wrong("the order was not carried out in the end", 0);
    return all_requests_are_right();
}

static bool poison_is_cleared(void) {
    static char path[PATH_BYTES];
    if (strstr(life_words(), "the event file is poisoned; reboot or verify it") == NULL) return false;
    (void)snprintf(path, sizeof path, "%s/data/events.raw.poisoned", order_kit_folder);
    return unlink(path) == 0;
}

static bool starts_in_the_end(void) {
    if (life_start() && life_serves()) return true;
    return poison_is_cleared() && life_start() && life_serves();
}

static bool ended_after_the_exchange(void) {
    return strstr(answer_file(), "\nstate serving\n") != NULL && !stopped_in_the_exchange();
}

static bool went_on_with_the_new_one(void) {
    if (strstr(life_words(), "the program ended twice with this application") != NULL) return true;
    if (strstr(life_words(), "exchanged; ") != NULL) return is_wrong("the old one started after the exchange", 0);
    if (strstr(life_words(), "newer build") != NULL) return is_wrong("a start after the exchange skipped records", 0);
    return the_new_one_answers() || is_wrong("the new one did not go on", 0);
}

bool harm_holds(bool carried_out) {
    const bool put_back = stopped_in_the_exchange();
    const bool settled = ended_after_the_exchange();
    if (!starts_in_the_end()) return is_silent();
    if (put_back && strstr(life_words(), "newer build") != NULL) return is_wrong("the old one found what the new one wrote", 0);
    if (settled && !went_on_with_the_new_one()) return false;
    if (!one_of_the_two_answers()) return is_wrong("none of the two answers", 0);
    if (!all_requests_are_right() || !is_carried_out(carried_out)) return false;
    life_kill();
    return true;
}

static bool a_try_is_marked(void) {
    static char path[PATH_BYTES];
    (void)snprintf(path, sizeof path, "%s/data/application.try", order_kit_folder);
    return access(path, F_OK) == 0;
}

static bool is_marked_as_poisoned(void) {
    static char path[PATH_BYTES];
    (void)snprintf(path, sizeof path, "%s/data/events.raw.poisoned", order_kit_folder);
    return access(path, F_OK) == 0;
}

static bool ended_wrongly(int32_t code) {
    (void)snprintf(problem, sizeof problem, "it ended with %d", code);
    return false;
}

static bool ends_like_a_stop(const steps_order *order, const steps_seen *steps) {
    const bool before_it_listens_to_signals = order->until_ready && steps->code == -SIGTERM;
    return steps->code == 0 || before_it_listens_to_signals;
}

static bool is_stopped_well(const steps_order *order, const steps_seen *steps) {
    if (order->harm != STEPS_STOP || !steps->harmed) return true;
    if (!steps->by_itself) return is_wrong("a stop did not end it within calls", order->runs_on);
    if (!ends_like_a_stop(order, steps)) return ended_wrongly(steps->code);
    if (strstr(answer_file(), "\ntries 0\n") == NULL || a_try_is_marked()) return is_wrong("a stop was counted as a try", 0);
    return strstr(answer_file(), "\nstate refused\n") == NULL || is_wrong("a stop refused the order", 0);
}

static bool is_ended_well_by_the_disk(const steps_order *order, const steps_seen *steps) {
    const bool by_the_disk = order->harm == STEPS_FAIL || order->harm == STEPS_FULL;
    if (!by_the_disk || !steps->harmed || !steps->by_itself) return true;
    if (steps->code == ROOT_EXIT_FAILED && is_marked_as_poisoned()) return true;
    return steps->code == ROOT_EXIT_HOST || steps->code == ROOT_EXIT_AGAIN || ended_wrongly(steps->code);
}

const char *harm_problem(void) {
    return problem;
}

const char *harm_at(steps_order order, steps_seen *steps) {
    bool strict = order.harm == STEPS_KILL || order.harm == STEPS_STOP;
    int32_t process;
    (void)snprintf(problem, sizeof problem, "right");
    if (!life_restore()) return "the files before were not laid out";
    process = life_start_traced();
    if (process < 0 || !harm_client_begins()) return "it did not start";
    order.counted = &seen->steps;
    order.told = of_steps[1];
    seen->paced = true;
    *steps = steps_follow(process, order);
    if (!steps->ended || !harm_client_ends()) return "it was not followed to its end";
    if (!is_stopped_well(&order, steps) || !is_ended_well_by_the_disk(&order, steps)) return problem;
    return harm_holds(strict) ? "right" : problem;
}

uint32_t harm_drawn(uint32_t seed, uint32_t most) {
    return (seed * (uint32_t)SPREAD ^ seed << 7) % most + 1u;
}

const char *harm_over(harm_share share) {
    static char told[HARM_SHOWN * 2];
    steps_seen steps = {.harmed = true};
    if (!lay_for(&share)) return "the files were not laid";
    for (uint32_t point = share.first + 1u; steps.harmed && point < HARM_POINTS_MOST; point += share.shares) {
        steps_order order = share.order;
        const char *found;
        order.harm_at = point;
        if (order.harm != STEPS_STOP) order.runs_on = order.runs_on == 0 ? 0 : harm_drawn(point, order.runs_on);
        found = harm_at(order, &steps);
        (void)snprintf(told, sizeof told, "step %u: %s", point, found);
        if (strcmp(found, "right") != 0) return told;
    }
    if (steps.calls >= share.least && !steps.harmed) return "right";
    (void)snprintf(told, sizeof told, "%s: %u steps, ended with %d", steps.harmed ? "no end" : "too few steps", steps.calls, steps.code);
    return told;
}
