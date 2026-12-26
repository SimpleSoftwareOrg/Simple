#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/explore/explorebook/tests/explorebook_kit.h"

static explorebook_test_run replay_run;
static explorebook_book saved_book;

static const explorebook_test_target_args shop_target = {
    .version = 1, .good_version = 10, .app_first = 1, .screens_first = 1, .target = 1, .project = 2,
    .rank = EXPLORE_RANK_LIVE, .kind = EXPLORE_KIND_EXPLORER, .is_on = 1, .live = 1, .name = "shop"};

static const explorebook_test_target_args fuzz_target = {
    .version = 2, .good_version = 11, .app_first = 2, .screens_first = 0, .target = 2, .project = 3,
    .rank = EXPLORE_RANK_LIVE, .kind = EXPLORE_KIND_RANDOM_INPUT, .is_on = 1, .live = 1, .name = "fuzz"};

static uint32_t next_rand(uint32_t *seed) {
    uint32_t val = *seed;
    val ^= val << 13;
    val ^= val >> 17;
    val ^= val << 5;
    *seed = val;
    return val;
}

static void setup_replay_run(uint32_t limit) {
    explorebook_test_limit_args lim = {.answer_to = 2, .limit = limit, .person = 1, .caller = EXPLORE_CALLER_PERSON};
    explorebook_rule_ref ref = {.rule_part = 55, .target = 1, .rule_family = EXPLORE_FAMILY_PLATFORM};
    explorebook_test_open_base(&replay_run, &shop_target, &fuzz_target);
    (void)explorebook_test_limit(&replay_run, &lim);
    explorebook_test_promote_rule(&replay_run, 1, &ref);
}

static void t_a_replay_gives_the_same_book(ctest_t *test) {
    explorebook_test_simple_case_args one_args = {.version = 1, .cause = 3001, .rule_part = 55, .target = 1,
                                                  .rule_family = EXPLORE_FAMILY_PLATFORM, .runs = 3, .came_back = 3};
    explorebook_test_simple_case_args two_args = one_args;
    two_args.cause = 3002;
    two_args.came_back = 2;
    explorebook_test_again_args again = {.version = 1, .target = 1, .cause = 3001, .times = 15};
    setup_replay_run(5);
    uint64_t one = explorebook_test_open_simple_case(&replay_run, &one_args);
    CHECK(test, one != 0);
    CHECK(test, explorebook_test_open_simple_case(&replay_run, &two_args) != 0);
    (void)explorebook_test_found_again(&replay_run, &again);
    explorebook_test_closed_args close_args = {.case_number = one, .version = 1, .cause = 3001, .app_first = 1,
                                               .screens_first = 1, .target = 1, .project = 2,
                                               .how = EXPLORE_HOW_REPAIRED, .quiet = EXPLORE_QUIET_UNTIL_NEWER};
    (void)explorebook_test_close_case(&replay_run, &close_args);
    memcpy(&saved_book, explorebook_test_book(&replay_run), sizeof saved_book);
    CHECK_EQ_U64(test, evtest_kit_refold(&replay_run.kit), EVTEST_OK);
    CHECK_EQ_MEM(test, explorebook_test_book(&replay_run), sizeof saved_book, &saved_book, sizeof saved_book);
}

typedef struct random_bag {
    uint64_t finds[16];
    uint64_t causes[16];
    uint32_t seed;
    uint32_t count;
} random_bag;

static void step_random(random_bag *bag) {
    uint32_t pick = next_rand(&bag->seed) % 5;
    if (pick == 0 || pick == 1) {
        uint64_t cause = 100 + (next_rand(&bag->seed) % 30);
        uint32_t tgt = (next_rand(&bag->seed) % 2) + 1;
        explorebook_test_found_args find_args = {.version = tgt, .cause = cause, .rule_part = 55, .target = tgt,
                                                 .steps = 5, .rule_family = EXPLORE_FAMILY_PLATFORM,
                                                 .way = tgt == 1 ? EXPLORE_WAY_USED : EXPLORE_WAY_RANDOM_INPUT,
                                                 .rule_text = "rand"};
        uint64_t seq = explorebook_test_found(&replay_run, &find_args);
        if (seq == 0) return;
        bag->finds[bag->count % 16] = seq;
        bag->causes[bag->count % 16] = cause;
        bag->count++;
    } else if (pick == 2 && bag->count > 0) {
        uint32_t slot = next_rand(&bag->seed) % (bag->count < 16 ? bag->count : 16);
        explorebook_test_checked_args chk = {.find = bag->finds[slot], .cause = bag->causes[slot], .steps = 2,
                                             .runs = 3, .came_back = (uint8_t)((next_rand(&bag->seed) % 3) + 1),
                                             .end = EXPLORE_END_ALL_RUNS, .finished = 1, .digest_mark = 6,
                                             .list_bytes = 64};
        (void)explorebook_test_checked(&replay_run, &chk);
    } else if (pick == 3) {
        explorebook_test_again_args again = {.version = 1, .target = 1, .cause = 100 + (next_rand(&bag->seed) % 30),
                                             .times = 3};
        (void)explorebook_test_found_again(&replay_run, &again);
    } else {
        (void)explorebook_test_tick(&replay_run, (uint32_t)(replay_run.now_s + 1));
    }
}

static void t_random_records_keep_the_limit(ctest_t *test) {
    random_bag bag = {.seed = 0x1508BEEFu};
    setup_replay_run(7);
    for (uint32_t step = 0; step < 300; step++) {
        step_random(&bag);
        CHECK(test, explorebook_test_book(&replay_run)->cases_since_limit <= 7);
    }
    CHECK(test, explorebook_test_count_slot(&replay_run, EXPLOREBOOK_BIND_CASE_OPENED) <= 7);
    memcpy(&saved_book, explorebook_test_book(&replay_run), sizeof saved_book);
    CHECK_EQ_U64(test, evtest_kit_refold(&replay_run.kit), EVTEST_OK);
    CHECK_EQ_MEM(test, explorebook_test_book(&replay_run), sizeof saved_book, &saved_book, sizeof saved_book);
}

CTEST_SUITE("explorebook_replay",
            {"a_replay_gives_the_same_book", t_a_replay_gives_the_same_book},
            {"random_records_keep_the_limit", t_random_records_keep_the_limit})
