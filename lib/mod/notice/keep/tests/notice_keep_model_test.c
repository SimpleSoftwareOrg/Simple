#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/notice/keep/tests/notice_keep_bench.h"
#include "lib/sim/simrng/simrng.h"

enum { STORIES = 12, STEPS = 60, CAUSES = 5, SYSTEMS = 2, BATCH_MOST = 7, WORDS = 3, SEED = 1601 };

typedef struct model_cause {
    uint64_t number;
    uint32_t change;
    uint32_t words;
    uint32_t since_s;
    uint32_t closed_s;
    bool open;
    bool over_was_last;
    uint64_t raised[SYSTEMS];
    uint64_t ended[SYSTEMS];
} model_cause;

typedef struct model {
    model_cause causes[CAUSES];
    uint64_t last_number;
    uint64_t source[SYSTEMS];
    uint32_t now_s;
} model;

static const char *const model_words[WORDS] = {"One.", "Two.", "Two too."};

static uint32_t drawn(simrng_t *random, uint32_t most) {
    return simrng_below(random, most) & UINT32_MAX;
}

static void model_opens(model *all, model_cause *cause, uint32_t words) {
    if (cause->number != 0 && (cause->open || all->now_s - cause->closed_s <= 600)) {
        cause->change++;
    } else {
        cause->number = ++all->last_number;
        cause->change = 1;
        cause->since_s = all->now_s;
    }
    cause->open = true;
    cause->words = words;
}

static void model_raise(model *all, model_cause *cause, const notice_raise *raise, uint32_t words) {
    uint32_t system = raise->source_system - 1u;
    uint64_t source = raise->source;
    bool late = source < cause->raised[system] || source < cause->ended[system];
    bool again = source == cause->raised[system];
    if (late) return;
    cause->raised[system] = source;
    cause->over_was_last = false;
    if (cause->open && cause->words == words) return;
    if (!cause->open && again) return;
    model_opens(all, cause, words);
}

static void model_over(model *all, uint32_t thing, uint32_t system, uint64_t source) {
    model_cause *cause = &all->causes[thing];
    if (cause->number == 0 || source < cause->raised[system]) return;
    if (!cause->over_was_last && source <= cause->ended[system]) return;
    if (source > cause->ended[system]) cause->ended[system] = source;
    cause->over_was_last = true;
    if (cause->open) cause->closed_s = all->now_s;
    cause->open = false;
}

static notice_keep_say draw_request(model *all, simrng_t *random) {
    uint32_t thing = drawn(random, CAUSES);
    uint32_t system = drawn(random, SYSTEMS);
    uint32_t words = drawn(random, WORDS);
    uint64_t source = all->source[system] + drawn(random, 6);
    notice_keep_say say = keep_bench_says(KEEP_BENCH_MACHINE, thing, source);
    if (source > all->source[system] + 3) all->source[system]++;
    say.words = model_words[words];
    say.raise.source_system = (system + 1u) & UINT8_MAX;
    if (drawn(random, 5) < 3) {
        model_raise(all, &all->causes[thing], &say.raise, words);
        return say;
    }
    say = keep_bench_ends(KEEP_BENCH_MACHINE, thing, source);
    say.over.source_system = (system + 1u) & UINT8_MAX;
    model_over(all, thing, system, source);
    return say;
}

static bool cause_agrees(const model_cause *cause, uint32_t thing) {
    const notice_row *row = keep_bench_row(KEEP_BENCH_MACHINE, thing);
    notice_texts texts;
    uint32_t place;
    if (!cause->open) return row == NULL || row->how != 0;
    if (row == NULL || row->how != 0 || row->kept.number != cause->number || row->kept.change != cause->change) return false;
    place = (row - keep_bench_state()->book.rows) & UINT32_MAX;
    return row->kept.since_s == cause->since_s && notice_book_texts(&keep_bench_state()->book, place, &texts) &&
           texts.words.len == strlen(model_words[cause->words]) &&
           memcmp(texts.words.bytes, model_words[cause->words], texts.words.len) == 0;
}

static bool agrees(const model *all) {
    for (uint32_t thing = 0; thing < CAUSES; thing++) {
        if (!cause_agrees(&all->causes[thing], thing)) return false;
    }
    return keep_bench_state()->book.last_number == all->last_number;
}

static void draw_source(simrng_t *random, uint32_t story) {
    uint64_t next = keep_bench_next();
    uint32_t back = drawn(random, 9);
    keep_bench_from(story % 2 == 0 || back == 0 || back > next ? 0 : next + 1 - back);
}

static bool each_alone(uint32_t count, uint32_t at_s, simrng_t *random, uint32_t story) {
    for (uint32_t index = 0; index < count; index++) {
        if (index > 0) draw_source(random, story);
        if (!keep_bench_send(&notice_keep_sent[index], at_s) || keep_bench_count(KEEP_BENCH_REFUSED) != 0) return false;
    }
    return true;
}

static bool one_step(model *all, simrng_t *random, uint32_t story) {
    static const uint32_t waits[] = {0, 0, 1, 299, 300, 301, 600, 601, KEEP_BENCH_HOUR, 2 * KEEP_BENCH_DAY};
    uint32_t count = drawn(random, BATCH_MOST) + 1u;
    all->now_s += waits[drawn(random, sizeof waits / sizeof waits[0])];
    for (uint32_t index = 0; index < count; index++) notice_keep_sent[index] = draw_request(all, random);
    draw_source(random, story);
    if (count < 4 ? !each_alone(count, all->now_s, random, story) : !keep_bench_many(count, all->now_s)) return false;
    return keep_bench_count(KEEP_BENCH_REFUSED) == 0 && agrees(all);
}

static void t_the_list_agrees_with_a_simple_model(ctest_t *test) {
    static model all;
    simrng_t random;
    simrng_seed(&random, SEED);
    for (uint32_t story = 0; story < STORIES; story++) {
        all = (model){.source = {10, 10}, .now_s = KEEP_BENCH_T0};
        CHECK(test, keep_bench_open(false));
        for (uint32_t step = 0; step < STEPS; step++) CHECK(test, one_step(&all, &random, story));
        CHECK(test, all.last_number > 3);
        CHECK(test, keep_bench_replays());
    }
}

CTEST_SUITE("notice_keep_model", {"the_list_agrees_with_a_simple_model", t_the_list_agrees_with_a_simple_model})
