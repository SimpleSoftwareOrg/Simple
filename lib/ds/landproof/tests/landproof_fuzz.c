#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/ds/landproof/tests/landproof_kit.h"

enum { RECORD = 5, QUESTIONS = 160, NEAR = 4, FAR = 96, HALF = 128, FAULTS = 160, NUMBERS = 6, REDS = 19, VERDICTS = 5 };
enum { FOREIGN = 1, NONE = 2, RULE = 4, FEW = 8, TREE = 16, SHORT = 32, SAME = 64 };
enum { ENDLESS = 224, NEAR_THE_END = 2 };

typedef struct landproof_seen {
    landquestion_digest question;
    uint64_t open;
    bool red;
} landproof_seen;

static landproof_kit g_kit;
static landproof g_before;
static landproof_seen g_seen[QUESTIONS];
static landquestion g_questions[QUESTIONS];
static buildask_order g_orders[QUESTIONS];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static uint32_t question_of(uint8_t pick) {
    return pick < FAR ? pick % NEAR : pick - (uint32_t)FAR;
}

static void prepare(void) {
    if (g_questions[0].use != 0) return;
    for (uint32_t index = 0; index < QUESTIONS; index++) {
        landproof_kit_question(&g_kit, index);
        landproof_kit_order(&g_kit);
        require(g_kit.ready);
        g_questions[index] = g_kit.question;
        g_orders[index] = g_kit.order;
    }
}

static void make_lines(uint8_t pick) {
    uint64_t lines = (pick & SAME) != 0 && g_kit.answer.red < REDS ? g_kit.answer.red : pick % REDS;
    for (uint64_t line = 0; line < lines; line++) {
        landproof_kit_line(&g_kit, (pick & SAME) != 0 ? line : line + pick, (landproof_why)(1u + (pick + line) % LANDPROOF_OWED_BY_AGREEMENT));
        if ((pick & TREE) != 0) g_kit.lines[line].tree.bytes[0] ^= 1u;
    }
}

static uint64_t reds_in(uint8_t pick) {
    return pick < ENDLESS ? pick % REDS : UINT64_MAX - pick % NEAR_THE_END;
}

static void make(const uint8_t *data) {
    uint32_t flags = data[3] < FAULTS ? 0 : data[3];
    g_kit.question = g_questions[question_of(data[0])];
    g_kit.order = g_orders[question_of(data[0])];
    landproof_kit_answer(&g_kit, data[1] % NUMBERS);
    if (data[2] >= HALF) landproof_kit_red(&g_kit, reds_in(data[2]));
    if ((flags & SHORT) != 0) g_kit.answer.verdict = data[1] % VERDICTS;
    if ((flags & FOREIGN) != 0) g_kit.answer.key.bytes[data[1] % BUILDASK_DIGEST_BYTES] ^= 1u;
    if ((flags & NONE) != 0) g_kit.ask.answer = NULL;
    if ((flags & RULE) != 0) g_kit.answer.checks[0].said = BUILDASK_CHECK_RED;
    if ((flags & FEW) != 0) g_kit.answer.covered = data[1] % LANDPROOF_KIT_PAIRS;
    g_kit.answer.level = data[1] % (BUILDASK_CLEAN_MACHINE + 1u);
    g_kit.ask.level = BUILDASK_REHEARSAL;
    make_lines(data[4]);
}

static bool is_real_red(void) {
    const buildask_answer *answer = g_kit.ask.answer;
    if (answer == NULL || g_kit.ask.number == 0 || answer->verdict == BUILDASK_MACHINE_FAULT) return false;
    if (memcmp(&answer->key, &g_kit.order.question.key, sizeof answer->key) != 0) return false;
    return answer->red != 0 || answer->checks[0].said == BUILDASK_CHECK_RED;
}

static bool has_line(core_str_t name) {
    for (size_t line = 0; line < g_kit.ask.line_count; line++) {
        const landproof_line *one = &g_kit.lines[line];
        bool steady = one->why == LANDPROOF_UNSTEADY && memcmp(&one->tree, &g_kit.order.question.tree, sizeof one->tree) != 0;
        if (core_str_eq(one->check, name) && one->number != 0 && !steady) return true;
    }
    return false;
}

static bool is_cleared(void) {
    if (g_kit.answer.red > BUILDASK_REDS || g_kit.answer.checks[0].said == BUILDASK_CHECK_RED) return false;
    for (uint64_t red = 0; red < g_kit.answer.red; red++) {
        if (!has_line(g_kit.answer.reds[red].name)) return false;
    }
    return g_kit.answer.red == g_kit.ask.line_count;
}

static void note_red(landproof_seen *seen) {
    seen->red = true;
    if (seen->open != 0 && seen->open != g_kit.ask.number) return;
    seen->open = is_cleared() ? 0 : g_kit.ask.number;
}

static void check_landing(const landproof_seen *seen) {
    require(g_kit.ask.answer != NULL && g_kit.answer.covered == LANDPROOF_KIT_PAIRS && g_kit.answer.level >= BUILDASK_REHEARSAL);
    require(memcmp(&g_kit.answer.key, &g_kit.order.question.key, sizeof g_kit.answer.key) == 0);
    require(g_kit.answer.verdict == BUILDASK_GREEN || g_kit.answer.verdict == BUILDASK_RED);
    require(seen->red == (g_kit.view.result == LANDPROOF_RED_ALL_CLEARED));
    require(seen->open == 0 && is_cleared());
}

static void forget(void) {
    for (size_t index = 0; index < QUESTIONS; index++) {
        if (memcmp(&g_seen[index].question, &g_kit.view.dropped_question, sizeof g_seen[index].question) != 0) continue;
        g_seen[index].red = false;
        g_seen[index].open = 0;
    }
}

static bool was_known(void) {
    for (uint64_t row = 0; row < g_before.count; row++) {
        if (memcmp(&g_before.rows[row].question, &g_kit.question.digest, sizeof g_kit.question.digest) == 0) return true;
    }
    return false;
}

static void check_table(bool real, bool known) {
    require(g_kit.proof.count <= LANDPROOF_ROWS && g_kit.proof.count >= g_before.count);
    require(g_kit.view.dropped == (g_before.count == LANDPROOF_ROWS && !known && g_kit.view.stands != 0));
    require(real || g_kit.view.result == LANDPROOF_GREEN || memcmp(&g_before, &g_kit.proof, sizeof g_before) == 0);
}

static void step(const uint8_t *data) {
    landproof_seen *seen = &g_seen[question_of(data[0])];
    bool real;
    make(data);
    real = is_real_red();
    g_before = g_kit.proof;
    if (real) note_red(seen);
    (void)landproof_kit_judge(&g_kit);
    require(!seen->red || g_kit.view.result != LANDPROOF_GREEN);
    if (landproof_kit_lands(&g_kit)) check_landing(seen);
    if (g_kit.view.dropped) forget();
    check_table(real, was_known());
}

static void begin(uint8_t start) {
    uint32_t rows = start < HALF ? start % NEAR : start - (uint32_t)HALF + 1u;
    landproof_kit_begin(&g_kit);
    prepare();
    for (uint32_t index = 0; index < QUESTIONS; index++) g_seen[index] = (landproof_seen){.question = g_questions[index].digest};
    for (uint32_t row = 0; row < rows; row++) {
        uint8_t record[RECORD] = {0, 1, 0, 0, 0};
        record[0] = (FAR + row) & UINT8_MAX;
        record[2] = row % 2u != 0 ? HALF : 0;
        step(record);
    }
    require(g_kit.proof.count == rows);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    begin(size == 0 ? 0 : data[0]);
    for (size_t start = 1; start + RECORD <= size; start += RECORD) step(&data[start]);
    return 0;
}
