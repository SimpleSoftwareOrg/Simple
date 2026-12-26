#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/mod/explore/explorebook/tests/explorebook_kit.h"

static explorebook_test_run fuzz_run;
static explorebook_book fuzz_saved;

static const explorebook_test_target_args fuzz_shop = {
    .version = 1, .good_version = 10, .app_first = 1, .screens_first = 1, .target = 1, .project = 2,
    .rank = EXPLORE_RANK_LIVE, .kind = EXPLORE_KIND_EXPLORER, .is_on = 1, .live = 1, .name = "shop"};

static const explorebook_test_target_args fuzz_rand = {
    .version = 2, .good_version = 11, .app_first = 2, .screens_first = 0, .target = 2, .project = 3,
    .rank = EXPLORE_RANK_LIVE, .kind = EXPLORE_KIND_RANDOM_INPUT, .is_on = 1, .live = 1, .name = "fuzz"};

typedef struct fuzz_cursor {
    uint64_t last_find;
    uint64_t last_cause;
} fuzz_cursor;

static void step_find_or_check(const uint8_t *data, fuzz_cursor *cursor) {
    uint32_t tgt = (uint32_t)((data[1] % 2) + 1);
    uint64_t cause = (uint64_t)(100 + (data[2] % 40));
    uint64_t rule = (uint64_t)(50 + (data[3] % 8));
    if ((data[0] % 8) == 0) {
        explorebook_test_found_args args = {.version = tgt, .cause = cause, .rule_part = rule, .target = tgt,
                                            .steps = (uint32_t)(data[4] + 1), .rule_family = EXPLORE_FAMILY_PLATFORM,
                                            .way = tgt == 1 ? EXPLORE_WAY_USED : EXPLORE_WAY_RANDOM_INPUT,
                                            .rule_text = "rule"};
        uint64_t seq = explorebook_test_found(&fuzz_run, &args);
        if (seq == 0) return;
        cursor->last_find = seq;
        cursor->last_cause = cause;
    } else if (cursor->last_find != 0) {
        explorebook_test_checked_args chk = {.find = cursor->last_find, .cause = cursor->last_cause, .steps = 2,
                                             .runs = 3, .came_back = (uint8_t)(data[4] % 4),
                                             .end = EXPLORE_END_ALL_RUNS, .finished = 1, .digest_mark = 3,
                                             .list_bytes = 64};
        (void)explorebook_test_checked(&fuzz_run, &chk);
    }
}

static void step_control(const uint8_t *data, uint32_t tgt, uint64_t rule, uint8_t kind) {
    if (kind == 4) {
        uint8_t caller = (data[5] & 2u) != 0 ? EXPLORE_CALLER_PERSON : EXPLORE_CALLER_PROGRAM;
        explorebook_test_switch_args sw_args = {.target = data[4] % 3, .person = 1, .is_on = data[5] & 1u,
                                                .caller = caller, .answer_to = 1};
        (void)explorebook_test_switch(&fuzz_run, &sw_args);
    } else if (kind == 5) {
        explorebook_test_said_args say = {.rule_part = rule, .target = tgt, .person = 1,
                                          .rule_family = EXPLORE_FAMILY_PLATFORM,
                                          .say = (uint8_t)((data[4] % 3) + 1), .caller = EXPLORE_CALLER_PERSON};
        (void)explorebook_test_rule_said(&fuzz_run, &say);
    } else if (kind == 6) {
        (void)explorebook_test_tick(&fuzz_run, (uint32_t)(fuzz_run.now_s + 1));
    } else {
        explorebook_test_limit_args lim = {.limit = (uint32_t)((data[4] % 10) + 1), .person = 1,
                                           .caller = EXPLORE_CALLER_PERSON, .answer_to = 1};
        (void)explorebook_test_limit(&fuzz_run, &lim);
    }
}

static void step_rule_or_ctl(const uint8_t *data) {
    uint32_t tgt = (uint32_t)((data[1] % 2) + 1);
    uint64_t cause = (uint64_t)(100 + (data[2] % 40));
    uint64_t rule = (uint64_t)(50 + (data[3] % 8));
    uint8_t kind = (uint8_t)(data[0] % 8);
    if (kind == 2) {
        explore_judged_row row = {.rule_part = rule, .times = (uint32_t)((data[4] % 5) * 300),
                                  .rule_family = EXPLORE_FAMILY_PLATFORM,
                                  .state = (data[4] % 5) == 0 ? EXPLORE_RULE_NEVER_LOOKED : EXPLORE_RULE_LOOKED};
        explorebook_test_judged_args args = {.version = tgt, .target = tgt, .rows = &row, .count = 1};
        (void)explorebook_test_judged(&fuzz_run, &args);
    } else if (kind == 3) {
        explorebook_test_again_args again = {.version = tgt, .target = tgt, .cause = cause,
                                             .times = (uint32_t)(data[4] + 1)};
        (void)explorebook_test_found_again(&fuzz_run, &again);
    } else {
        step_control(data, tgt, rule, kind);
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    fuzz_cursor cursor = {0, 0};
    size_t pos = 0;
    explorebook_test_open_base(&fuzz_run, &fuzz_shop, &fuzz_rand);
    while (pos + 6 <= size && pos < 192) {
        if ((data[pos] % 8) < 2) step_find_or_check(data + pos, &cursor);
        else step_rule_or_ctl(data + pos);
        pos += 6;
    }
    const explorebook_book *book = explorebook_test_book(&fuzz_run);
    uint32_t limit = book->limit == 0 ? EXPLOREBOOK_DEFAULT_LIMIT : book->limit;
    if (book->cases_since_limit > limit) __builtin_trap();
    memcpy(&fuzz_saved, book, sizeof fuzz_saved);
    if (evtest_kit_refold(&fuzz_run.kit) != EVTEST_OK) __builtin_trap();
    if (memcmp(explorebook_test_book(&fuzz_run), &fuzz_saved, sizeof fuzz_saved) != 0) __builtin_trap();
    return 0;
}
