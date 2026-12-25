#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/ds/proofrule/proofrule.h"

enum { HEAD = 6, GROUP = 4, GROUPS = 12, INPUT = HEAD + GROUP * GROUPS, MOST_RUNS = 65, FINDS = 2, PARTS = 31 };
enum { TREES = 42, FIRST_GOOD = 10, FEW_TREES = 14, PLACES = 6, SAID = 6, KEYS = 3, QUIET = 3, UNBUILT = 4, WORDS = 5 };
enum { ENOUGH_REPEATS = 20, FEWEST = 30, BASE_REPEATS = 19, BASE_GOOD = 29 };

typedef struct figures {
    uint32_t quiet_versions;
    uint32_t repeats;
} figures;

typedef struct tally {
    uint32_t words[PLACES][TREES][WORDS];
    uint32_t first[TREES];
    bool version[TREES];
    bool named[TREES];
} tally;

typedef struct rows {
    proofrule_run runs[MOST_RUNS];
    uint64_t finds[FINDS];
    uint32_t count;
} rows;

static rows g_rows;
static tally g_tally;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static void add(uint32_t times, proofrule_run run) {
    for (uint32_t time = 0; time < times; time++) {
        g_rows.runs[g_rows.count] = run;
        g_rows.count++;
    }
}

static void add_base(uint8_t byte) {
    uint32_t good = BASE_GOOD + (byte >> 2) % KEYS;
    add(1, (proofrule_run){1, 1, PROOFRULE_BROKEN, PROOFRULE_RED});
    add(BASE_REPEATS + (byte >> 1) % 2u, (proofrule_run){2, 0, PROOFRULE_REPAIRED, PROOFRULE_GREEN});
    add(1, (proofrule_run){3, 1, PROOFRULE_TAKEN_OUT, PROOFRULE_RED});
    for (uint32_t tree = 0; tree < good; tree++) add(1, (proofrule_run){FIRST_GOOD + tree, 0, PROOFRULE_GOOD, PROOFRULE_GREEN});
}

static void add_group(const uint8_t *group) {
    proofrule_run run = {
        .tree = group[1] % FEW_TREES,
        .key = group[2] % KEYS,
        .where = (proofrule_where)(group[0] % PLACES),
        .said = (proofrule_said)(group[0] / PLACES % SAID),
    };
    if (group[3] < g_rows.count) g_rows.runs[group[3]] = run;
    else add(1, run);
}

static bool good_run(const proofrule_run *run) {
    bool place = run->where == PROOFRULE_BROKEN || run->where == PROOFRULE_REPAIRED || run->where == PROOFRULE_TAKEN_OUT || run->where == PROOFRULE_GOOD;
    return place && run->said != 0 && run->said < SAID - 1 && run->tree > 0;
}

static bool good_question(const proofrule_question *question) {
    bool wants_red = question->asked % 2 == 1 || question->asked / PROOFRULE_PART_TAKEN_OUT % 2 == 1;
    if (question->asked == 0 || question->asked > PARTS) return false;
    if (question->expected == 0 && wants_red) return false;
    if (question->versions == 0 && question->asked >= PROOFRULE_PART_QUIET) return false;
    for (uint32_t index = 0; index < question->count; index++) {
        if (!good_run(&question->runs[index])) return false;
    }
    return true;
}

static uint32_t word_of(const proofrule_run *run) {
    if (run->said == PROOFRULE_GREEN) return QUIET;
    return run->said == PROOFRULE_DID_NOT_BUILD ? UNBUILT : (uint32_t)run->key;
}

static void tally_up(const proofrule_question *question) {
    memset(&g_tally, 0, sizeof g_tally);
    for (uint32_t find = 0; find < question->find_count; find++) g_tally.named[question->finds[find]] = true;
    for (uint32_t index = 0; index < question->count; index++) {
        const proofrule_run *run = &question->runs[index];
        if (run->said == PROOFRULE_MACHINE_FAILED) continue;
        g_tally.words[run->where][run->tree][word_of(run)]++;
        if (run->where != PROOFRULE_GOOD || g_tally.version[run->tree]) continue;
        g_tally.version[run->tree] = true;
        g_tally.first[run->tree] = word_of(run);
    }
    for (uint32_t tree = 0; tree < TREES; tree++) {
        if (g_tally.named[tree]) memset(g_tally.words[PROOFRULE_GOOD][tree], 0, sizeof g_tally.words[PROOFRULE_GOOD][tree]);
    }
}

static uint32_t on_tree(uint32_t tree, uint32_t word) {
    uint32_t sum = 0;
    for (uint32_t place = 0; place < PLACES; place++) sum += g_tally.words[place][tree][word];
    return sum;
}

static uint32_t in_place(uint32_t place, uint32_t word) {
    uint32_t sum = 0;
    for (uint32_t tree = 0; tree < TREES; tree++) sum += g_tally.words[place][tree][word];
    return sum;
}

static bool only_word(uint32_t place, uint64_t wanted) {
    for (uint32_t word = 0; word < WORDS; word++) {
        if ((in_place(place, word) > 0) != (word == wanted)) return false;
    }
    return true;
}

static bool one_word_each(void) {
    for (uint32_t tree = 0; tree < TREES; tree++) {
        uint32_t different = 0;
        for (uint32_t word = 0; word < WORDS; word++) different += on_tree(tree, word) > 0 ? 1 : 0;
        if (different > 1) return false;
    }
    return true;
}

static uint32_t most_repeats(void) {
    uint32_t most = 0;
    for (uint32_t tree = 0; tree < TREES; tree++) {
        for (uint32_t word = 0; word < UNBUILT; word++) most = on_tree(tree, word) > most ? on_tree(tree, word) : most;
    }
    return most;
}

static uint32_t quiet_versions(void) {
    uint32_t quiet = 0;
    for (uint32_t tree = 0; tree < TREES; tree++) {
        if (g_tally.version[tree] && !g_tally.named[tree] && g_tally.first[tree] == QUIET) quiet++;
    }
    return quiet;
}

static bool quiet_enough(uint32_t versions) {
    uint32_t needed = versions;
    for (uint32_t key = 0; key < KEYS; key++) {
        if (in_place(PROOFRULE_GOOD, key) > 0) return false;
    }
    for (uint32_t tree = 0; tree < TREES; tree++) {
        if (g_tally.version[tree] && g_tally.named[tree] && needed > 0) needed--;
    }
    return quiet_versions() >= (needed < FEWEST ? FEWEST : needed);
}

static bool proven_plain(const proofrule_question *question) {
    uint32_t missing = 0;
    if (!only_word(PROOFRULE_BROKEN, question->expected)) missing += PROOFRULE_PART_BROKEN;
    if (!only_word(PROOFRULE_REPAIRED, QUIET)) missing += PROOFRULE_PART_REPAIRED;
    if (!only_word(PROOFRULE_TAKEN_OUT, question->expected)) missing += PROOFRULE_PART_TAKEN_OUT;
    if (!one_word_each() || most_repeats() < ENOUGH_REPEATS) missing += PROOFRULE_PART_STEADY;
    if (!quiet_enough(question->versions)) missing += PROOFRULE_PART_QUIET;
    return (question->asked & missing) == 0;
}

static figures figures_plain(const proofrule_question *question) {
    figures plain = {0};
    if (!proven_plain(question)) return plain;
    if ((question->asked & PROOFRULE_PART_QUIET) != 0) plain.quiet_versions = quiet_versions();
    if ((question->asked & PROOFRULE_PART_STEADY) != 0) plain.repeats = most_repeats();
    return plain;
}

static bool was_run(const proofrule_question *question, uint64_t tree) {
    for (uint32_t index = 0; index < question->count; index++) {
        if (question->runs[index].tree == tree) return true;
    }
    return false;
}

static void check_nothing(proofrule_answer answer) {
    require(answer.tree == 0 && answer.part == 0 && answer.seen == 0 && answer.needed == 0);
    require(answer.left_out == 0 && answer.quiet_versions == 0 && answer.repeats == 0);
}

static void check_refusal(const proofrule_question *question, proofrule_answer answer) {
    bool few = answer.reason == PROOFRULE_TOO_FEW;
    require(answer.part != 0 && (answer.part & (answer.part - 1)) == 0 && (answer.part & question->asked) != 0);
    require(few == (answer.needed != 0));
    if (few) require(answer.seen < answer.needed && answer.tree == 0);
    else require(answer.seen == 0 && was_run(question, answer.tree));
}

static void check(const proofrule_question *question, proofrule_answer answer) {
    bool proven = answer.reason == PROOFRULE_PROVEN;
    figures plain;
    tally_up(question);
    plain = figures_plain(question);
    require(proven == proven_plain(question) && answer.left_out == PARTS - question->asked);
    require(answer.quiet_versions == plain.quiet_versions && answer.repeats == plain.repeats);
    if (proven) require(answer.part == 0 && answer.tree == 0 && answer.seen == 0 && answer.needed == 0);
    else check_refusal(question, answer);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static const uint32_t versions[] = {0, 1, 30, 31, 32};
    uint8_t bytes[INPUT] = {0};
    size_t used = size < sizeof bytes ? size : sizeof bytes;
    proofrule_question question = {.runs = g_rows.runs, .finds = g_rows.finds};
    proofrule_answer answer;
    if (used > 0) memcpy(bytes, data, used);
    g_rows.count = 0;
    if (bytes[0] % 2 == 1) add_base(bytes[0]);
    for (size_t group = HEAD; group + GROUP <= used; group += GROUP) add_group(&bytes[group]);
    g_rows.finds[0] = bytes[4] % FEW_TREES;
    g_rows.finds[1] = bytes[5] % FEW_TREES;
    question.count = g_rows.count;
    question.asked = bytes[1] % (2 * (PARTS + 1));
    question.expected = bytes[2] % KEYS;
    question.versions = versions[bytes[3] % (sizeof versions / sizeof versions[0])];
    question.find_count = bytes[3] / 5 % (FINDS + 1);
    answer = proofrule_judge(&question);
    require((answer.reason != PROOFRULE_NO_QUESTION) == good_question(&question));
    if (answer.reason == PROOFRULE_NO_QUESTION) check_nothing(answer);
    else check(&question, answer);
    return 0;
}
