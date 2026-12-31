#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/sim/hostsim/tests/fixture.h"

enum { RUN_MS = 70000, UNAVAILABLE = 503, SECOND_EXCHANGE = 1, FILE_BYTES = 4194304 };

static const char KEYS_PATH[] = "/cdn-cgi/access/certs";
static unsigned char noted_file[FILE_BYTES];
static unsigned char silent_file[FILE_BYTES];

static bool peer_refuses_once(void) {
    hostsim_answer answer = {.host = hostsim_issuer_host(), .path = core_str_from_cstr(KEYS_PATH),
                             .status = UNAVAILABLE, .outcome = HTTPS_ANSWERED, .exchanged = 1, .times = 1};
    return hostsim_rule_add(&fix_sim, &answer) == 1;
}

static bool peer_answers_after(uint32_t delay_ms) {
    hostsim_answer answer = {.host = hostsim_issuer_host(), .path = core_str_from_cstr(KEYS_PATH),
                             .body = hostsim_jwks(), .status = 200, .outcome = HTTPS_ANSWERED, .exchanged = 1,
                             .delay_ms = delay_ms};
    return hostsim_rule_add(&fix_sim, &answer) == 2;
}

static bool start_with_peer(uint32_t delay_ms) {
    if (!fix_init() || !peer_refuses_once() || !peer_answers_after(delay_ms)) return false;
    return fix_start() == HOSTSIM_RUNNING;
}

static uint64_t second_exchange_ms(void) {
    const hostsim_exchange *asked = hostsim_exchange_at(&fix_sim, SECOND_EXCHANGE);
    return asked == NULL ? 0 : asked->at_ms;
}

static uint64_t learn_exchange_ms(void) {
    if (!start_with_peer(0) || hostsim_run_for(&fix_sim, RUN_MS) != HOSTSIM_RUNNING) return 0;
    return second_exchange_ms();
}

static const hostsim_client *call_during(uint32_t delay_ms, uint64_t asked_ms) {
    uint32_t client;
    if (!start_with_peer(delay_ms)) return NULL;
    client = fix_call(asked_ms + 100u, "caller01");
    if (client == 0 || hostsim_run_for(&fix_sim, RUN_MS) != HOSTSIM_RUNNING) return NULL;
    if (second_exchange_ms() != asked_ms || !hostsim_settled(&fix_sim, client)) return NULL;
    return hostsim_client_of(&fix_sim, client);
}

static void t_a_slow_peer_stalls_every_other_caller_for_its_length(ctest_t *test) {
    uint64_t asked_ms = learn_exchange_ms();
    const hostsim_client *caller;
    CHECK(test, asked_ms > 0);
    caller = call_during(700, asked_ms);
    CHECK(test, caller != NULL);
    if (caller == NULL) return;
    CHECK_EQ_U64(test, caller->accepted_ms, asked_ms + 700u);
    CHECK_EQ_U64(test, caller->accepted_ms - caller->arrive_ms, 600);
}

static void t_a_peer_that_answers_at_once_stalls_nobody(ctest_t *test) {
    uint64_t asked_ms = learn_exchange_ms();
    const hostsim_client *caller;
    CHECK(test, asked_ms > 0);
    caller = call_during(0, asked_ms);
    CHECK(test, caller != NULL);
    if (caller == NULL) return;
    CHECK_EQ_U64(test, caller->accepted_ms, caller->arrive_ms);
    CHECK_EQ_U64(test, hostsim_said(&fix_sim, "slow turn"), 0);
}

static uint32_t slow_lines_of(uint32_t delay_ms) {
    if (!start_with_peer(delay_ms) || hostsim_run_for(&fix_sim, RUN_MS) != HOSTSIM_RUNNING) return UINT32_MAX;
    return hostsim_said(&fix_sim, "slow turn");
}

static void t_a_slow_peer_is_one_line_that_names_https(ctest_t *test) {
    CHECK_EQ_U64(test, slow_lines_of(700), 1);
    CHECK_EQ_U64(test, hostsim_said(&fix_sim, "hostsim: slow turn: https 700 ms"), 1);
    CHECK_EQ_U64(test, hostsim_said(&fix_sim, "https 700 ms (look-up 0, connect 0, handshake 0, answer 700)"), 1);
    CHECK_EQ_U64(test, slow_lines_of(51), 1);
    CHECK_EQ_U64(test, slow_lines_of(50), 0);
}

static void t_the_split_of_a_turn_is_forgotten_with_the_next(ctest_t *test) {
    const root_spent *spent = &fix_sim.memory.counter.spent;
    CHECK_EQ_U64(test, slow_lines_of(700), 1);
    for (uint8_t part = 0; part < ROOT_SPENT_PARTS; part++) CHECK_EQ_U64(test, spent->millis[part], 0);
}

static size_t event_bytes(unsigned char *into) {
    ports_kfs_t files = hostsim_files(&fix_sim, HOSTSIM_PLACE_DATA);
    size_t got = 0;
    if (files.ops->read_all(files.ctx, core_str_from_cstr("events.raw"), (ports_room_t){into, FILE_BYTES}, &got) != PORTS_KFS_OK) return 0;
    return got;
}

static void t_the_line_is_in_no_stored_byte_and_the_file_replays(ctest_t *test) {
    size_t noted;
    size_t silent;
    core_str_t kept;
    CHECK_EQ_U64(test, slow_lines_of(700), 1);
    CHECK_EQ_I64(test, hostsim_stop(&fix_sim), ROOT_EXIT_OK);
    noted = event_bytes(noted_file);
    kept = (core_str_t){(const char *)noted_file, noted};
    CHECK(test, noted > 0);
    CHECK(test, core_str_find(kept, core_str_from_cstr("slow turn")) == CORE_NPOS);
    CHECK(test, core_str_find(kept, core_str_from_cstr("look-up")) == CORE_NPOS);
    CHECK(test, fix_replays_same());
    CHECK(test, start_with_peer(700));
    fix_sim.memory.loop.slow = (drvloop_slow_port){.context = NULL, .say = NULL};
    CHECK_EQ_I64(test, hostsim_run_for(&fix_sim, RUN_MS), HOSTSIM_RUNNING);
    CHECK_EQ_U64(test, hostsim_said(&fix_sim, "slow turn"), 0);
    CHECK_EQ_I64(test, hostsim_stop(&fix_sim), ROOT_EXIT_OK);
    silent = event_bytes(silent_file);
    CHECK_EQ_MEM(test, noted_file, noted, silent_file, silent);
}

CTEST_SUITE("hostsim_slow",
            {"a_slow_peer_stalls_every_other_caller_for_its_length", t_a_slow_peer_stalls_every_other_caller_for_its_length},
            {"a_peer_that_answers_at_once_stalls_nobody", t_a_peer_that_answers_at_once_stalls_nobody},
            {"a_slow_peer_is_one_line_that_names_https", t_a_slow_peer_is_one_line_that_names_https},
            {"the_split_of_a_turn_is_forgotten_with_the_next", t_the_split_of_a_turn_is_forgotten_with_the_next},
            {"the_line_is_in_no_stored_byte_and_the_file_replays", t_the_line_is_in_no_stored_byte_and_the_file_replays})
