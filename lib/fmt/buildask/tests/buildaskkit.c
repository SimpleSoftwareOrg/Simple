#include "lib/fmt/buildask/tests/buildaskkit.h"

#include <stdlib.h>
#include <string.h>

#include "lib/fmt/sha256/sha256.h"

enum { KIT_REQUIRED_COUNT = 3 };

enum { KIT_TREE = 1, KIT_AGAINST, KIT_IMAGE, KIT_POLICY, KIT_JUDGE, KIT_ASKER, KIT_TABLE, KIT_LOG, KIT_VERSION, KIT_QUICK = BUILDASKKIT_QUICK };

#define KIT_DIGEST(seed) {{(seed)}}

static const buildask_engine kit_engines[] = {{KIT_DIGEST(KIT_JUDGE), BUILDASK_JUDGE}, {KIT_DIGEST(KIT_QUICK), BUILDASK_QUICK}};

const buildask_rules buildaskkit_rules = {KIT_DIGEST(KIT_IMAGE), kit_engines, sizeof kit_engines / sizeof kit_engines[0],
                                          {BUILDASKKIT_REQUIRED, sizeof BUILDASKKIT_REQUIRED - 1u}};

buildask_digest buildaskkit_digest(uint8_t seed) {
    return (buildask_digest)KIT_DIGEST(seed);
}

buildask_digest buildaskkit_sum(const char *list) {
    buildask_digest sum = {{0}};
    if (!sha256_of(list, strlen(list), sum.bytes)) abort();
    return sum;
}

uint64_t buildaskkit_modes(uint32_t modes) {
    static const uint64_t counts[] = {0, 1, 1, 2, 1, 2, 2, 3};
    return counts[modes % (sizeof counts / sizeof counts[0])];
}

void buildaskkit_question(buildask_question *question) {
    *question = (buildask_question){
        .project = core_str_from_cstr("simple"),
        .tree = buildaskkit_digest(KIT_TREE),
        .against = buildaskkit_digest(KIT_AGAINST),
        .required = buildaskkit_sum(BUILDASKKIT_REQUIRED),
        .engine = buildaskkit_digest(KIT_JUDGE),
        .image = buildaskkit_digest(KIT_IMAGE),
        .policy = buildaskkit_digest(KIT_POLICY),
        .part = 1,
        .parts = 1,
        .wall_limit_ms = 600000,
        .memory_limit_bytes = 8000000000,
        .kind = BUILDASK_WHOLE,
        .use = BUILDASK_LAND,
        .modes = BUILDASK_RELEASE | BUILDASK_SANITIZER,
        .store = BUILDASK_STORE_ANY,
        .asker = buildaskkit_digest(KIT_ASKER),
    };
}

void buildaskkit_look(buildask_question *question, uint32_t kind, const char *names) {
    buildaskkit_question(question);
    question->kind = kind;
    question->use = BUILDASK_LOOK;
    question->targets = core_str_from_cstr(names);
    question->required = buildaskkit_sum(names);
}

void buildaskkit_order(buildask_order *order) {
    memset(order, 0, sizeof *order);
    buildaskkit_question(&order->question);
    order->workspace = 17;
    order->edit = 204;
    order->table = buildaskkit_digest(KIT_TABLE);
    order->avoid = 1u << 3 | 1u << 7;
    order->ended_count = 2;
    order->ended[0] = (buildask_ended){12, 90};
    order->ended[1] = (buildask_ended){15, 3};
}

static void kit_costs(buildask_answer *answer) {
    answer->ran = 4;
    answer->stored = 2;
    answer->waited_ms = 40;
    answer->ended_ms = 61000;
    answer->peak_bytes = 3000000000;
}

void buildaskkit_answer(buildask_answer *answer, const buildask_question *question) {
    memset(answer, 0, sizeof *answer);
    answer->key = question->key;
    answer->asker = question->asker;
    answer->engine = question->engine;
    answer->log = buildaskkit_digest(KIT_LOG);
    answer->verdict = BUILDASK_GREEN;
    answer->level = BUILDASK_SHARED_MACHINE;
    answer->engine_class = question->engine.bytes[0] == KIT_QUICK ? BUILDASK_QUICK : BUILDASK_JUDGE;
    answer->machine = BUILDASKKIT_MACHINE;
    answer->required = BUILDASKKIT_PAIRS;
    answer->covered = BUILDASKKIT_PAIRS;
    kit_costs(answer);
    answer->touched = 1;
    answer->touched_names[0] = core_str_from_cstr("lib/a/src/a.c");
    answer->check_count = 1;
    answer->checks[0] = (buildask_check_row){core_str_from_cstr("structure"), buildaskkit_digest(KIT_VERSION), 412, 0, BUILDASK_CHECK_GREEN,
                                             BUILDASK_ALWAYS};
}

void buildaskkit_full(buildask_answer *answer, const buildask_question *question) {
    buildaskkit_answer(answer, question);
    answer->verdict = BUILDASK_RED;
    answer->red = BUILDASK_REDS + 1u;
    answer->first_red_ms = 5000;
    answer->touched = BUILDASK_TOUCHED + 1u;
    answer->not_covered = core_str_from_cstr("the search for new inputs");
    answer->check_count = BUILDASK_CHECKS;
    for (size_t row = 0; row < BUILDASK_REDS; row++) {
        answer->reds[row] = (buildask_red){core_str_from_cstr("simple://lib/a:a_test"), core_str_from_cstr("want 3, got 4"), BUILDASKKIT_MACHINE};
    }
    for (size_t row = 0; row < BUILDASK_TOUCHED; row++) {
        answer->touched_names[row] = core_str_from_cstr("lib/a/a.h");
    }
    for (uint32_t row = 0; row < BUILDASK_CHECKS; row++) {
        answer->checks[row] = (buildask_check_row){core_str_from_cstr("suppressions"), buildaskkit_digest(KIT_VERSION), row, 1000u + row,
                                                   row % BUILDASK_CHECK_DID_NOT_RUN + 1u, row % BUILDASK_DRAWN + 1u};
    }
}

buildask_judged buildaskkit_judge_by_digest(const buildask_answer *answer, const buildask_question *question) {
    buildask_list list = {buildaskkit_sum(BUILDASKKIT_REQUIRED), KIT_REQUIRED_COUNT * buildaskkit_modes(question->modes),
                          buildask_check(question, &buildaskkit_rules) == BUILDASK_NO_REASON};
    buildask_rules rules = buildaskkit_rules;
    rules.required.len = 0;
    return buildask_judge_by_digest(answer, question, &rules, &list);
}

static core_str_t kit_written(const buildaskkit_text *text, bool written) {
    return written ? core_buf_str(&text->into) : (core_str_t){NULL, 0};
}

core_str_t buildaskkit_write_question(buildaskkit_text *text, buildask_question *question) {
    bool written = core_buf_init(&text->into, text->bytes, sizeof text->bytes) && buildask_question_write(&text->into, question);
    return kit_written(text, written);
}

core_str_t buildaskkit_write_order(buildaskkit_text *text, buildask_order *order) {
    bool written = core_buf_init(&text->into, text->bytes, sizeof text->bytes) && buildask_order_write(&text->into, order);
    return kit_written(text, written);
}

core_str_t buildaskkit_write_answer(buildaskkit_text *text, const buildask_answer *answer) {
    bool written = core_buf_init(&text->into, text->bytes, sizeof text->bytes) && buildask_answer_write(&text->into, answer);
    return kit_written(text, written);
}
