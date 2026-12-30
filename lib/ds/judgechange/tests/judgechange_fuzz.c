#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/ds/judgechange/judgechange.h"
#include "lib/ds/judgechange/tests/judgechange_kit.h"

enum { PARTS = JUDGECHANGE_KIT_PARTS, NUMBERS = 3, WORDS = 5, MOST = 8, SLOTS = 8 };

typedef struct fuzz_verdict {
    uint8_t judge[PARTS];
    uint8_t tree;
    uint8_t said;
    uint8_t required;
    uint8_t seen;
} fuzz_verdict;

typedef struct fuzz_input {
    uint8_t before[PARTS];
    uint8_t after[PARTS];
    uint8_t changed_tree;
    uint8_t merged_tree;
    uint8_t other_files;
    uint32_t count;
    fuzz_verdict verdicts[MOST];
} fuzz_input;

static fuzz_input g_input;
static judgechange_kit g_kit;
static const uint8_t *g_data;
static size_t g_left;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static uint8_t next(uint8_t limit) {
    if (g_left == 0) return 0;
    g_left--;
    return *g_data++ % limit;
}

static void read_question(void) {
    uint8_t least = next(2);
    for (uint32_t part = 0; part < PARTS; part++) {
        g_input.before[part] = next(NUMBERS);
        g_input.after[part] = next(NUMBERS);
        if (g_input.before[part] < least) g_input.before[part] = least;
        if (g_input.after[part] < least) g_input.after[part] = least;
    }
    g_input.changed_tree = next(NUMBERS);
    g_input.merged_tree = next(NUMBERS);
    g_input.other_files = next(2);
    if (g_input.changed_tree < least) g_input.changed_tree = least;
    if (g_input.merged_tree < least) g_input.merged_tree = least;
}

static void read_verdict(fuzz_verdict *verdict) {
    uint8_t slot;
    memcpy(verdict->judge, next(2) == 0 ? g_input.before : g_input.after, sizeof verdict->judge);
    slot = next(SLOTS);
    if (slot < PARTS) verdict->judge[slot] = next(NUMBERS);
    verdict->tree = next(NUMBERS);
    verdict->said = next(WORDS);
    verdict->required = next(NUMBERS);
    verdict->seen = next(NUMBERS + 1);
}

static uint32_t wanted_changed(void) {
    uint32_t changed = 0;
    for (uint32_t part = 0; part < PARTS; part++) {
        uint8_t before = g_input.before[part];
        uint8_t after = g_input.after[part];
        if (before * after == 0 || before != after) changed += 1u << part;
    }
    return changed;
}

static uint32_t wanted_lack(const uint8_t *judge, uint8_t tree, uint32_t ask) {
    uint32_t words[WORDS] = {0};
    for (uint32_t index = 0; index < g_input.count; index++) {
        const fuzz_verdict *verdict = &g_input.verdicts[index];
        bool fits = verdict->tree == tree && memcmp(verdict->judge, judge, PARTS) == 0;
        bool thin = verdict->required == 0 || verdict->seen < verdict->required;
        if (fits && !thin) words[verdict->said]++;
    }
    if (words[JUDGECHANGE_RED] != 0) return ask * 2;
    return words[JUDGECHANGE_GREEN] != 0 ? 0 : ask;
}

static judgechange_answer wanted(void) {
    judgechange_answer answer = {JUDGECHANGE_NO_QUESTION, wanted_changed(), 0};
    bool known = memchr(g_input.before, 0, PARTS) == NULL && memchr(g_input.after, 0, PARTS) == NULL;
    if (known && answer.changed == 0) answer.state = JUDGECHANGE_NO_CHANGE;
    if (!known || answer.changed == 0 || g_input.changed_tree * g_input.merged_tree == 0) return answer;
    answer.missing = g_input.other_files;
    answer.missing += wanted_lack(g_input.before, g_input.changed_tree, JUDGECHANGE_ASK_OLD);
    answer.missing += wanted_lack(g_input.after, g_input.merged_tree, JUDGECHANGE_ASK_NEW);
    answer.state = answer.missing == 0 ? JUDGECHANGE_LANDS : JUDGECHANGE_MISSING;
    return answer;
}

static judgechange_judge judge_of(const uint8_t *numbers) {
    return judgechange_kit_judge(numbers[0], numbers[1], numbers[2], numbers[3]);
}

static void put_verdict(judgechange_verdict *place, const fuzz_verdict *verdict) {
    place->tree = judgechange_kit_digest(verdict->tree);
    place->judge = judge_of(verdict->judge);
    place->said = (judgechange_said)verdict->said;
    place->required = verdict->required;
    place->seen = verdict->seen;
}

static void put_question(bool reversed) {
    judgechange_kit_begin(&g_kit);
    g_kit.question.before = judge_of(g_input.before);
    g_kit.question.after = judge_of(g_input.after);
    g_kit.question.changed_tree = judgechange_kit_digest(g_input.changed_tree);
    g_kit.question.merged_tree = judgechange_kit_digest(g_input.merged_tree);
    g_kit.question.other_files = g_input.other_files;
    g_kit.question.verdict_count = g_input.count;
    for (uint32_t index = 0; index < g_input.count; index++) {
        put_verdict(&g_kit.verdicts[reversed ? g_input.count - 1 - index : index], &g_input.verdicts[index]);
    }
}

static void check_same(const judgechange_answer *answer) {
    judgechange_answer said = judgechange_look(&g_kit.question);
    require(said.state == answer->state && said.changed == answer->changed && said.missing == answer->missing);
    require(said.state != JUDGECHANGE_LANDS || g_input.other_files == 0);
}

static void check_that_red_stays(uint32_t missing) {
    uint32_t reds = JUDGECHANGE_OLD_IS_RED | JUDGECHANGE_NEW_IS_RED;
    (void)judgechange_kit_old(&g_kit);
    (void)judgechange_kit_new(&g_kit);
    require((judgechange_look(&g_kit.question).missing & reds) == (missing & reds));
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    judgechange_answer answer;
    memset(&g_input, 0, sizeof g_input);
    g_data = data;
    g_left = size;
    read_question();
    while (g_left != 0 && g_input.count < MOST) read_verdict(&g_input.verdicts[g_input.count++]);
    answer = wanted();
    put_question(false);
    check_same(&answer);
    put_question(true);
    check_same(&answer);
    check_that_red_stays(answer.missing);
    return 0;
}
