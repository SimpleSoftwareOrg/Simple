#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/fmt/buildask/tests/buildaskkit.h"

enum { FUZZ_RECORDS = 3 };

static buildaskkit_text fuzz_text;
static buildaskkit_text fuzz_again;
static buildask_question fuzz_question;
static buildask_order fuzz_order;
static buildask_answer fuzz_answer;
static char fuzz_bytes[BUILDASKKIT_BYTES];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void fuzz_require(bool holds) {
    if (!holds) {
        abort();
    }
}

static core_str_t fuzz_read(core_str_t input, uint32_t record) {
    static const core_str_t refused = {NULL, 0};
    switch (record) {
        case 0:
            return buildask_question_read(input, &fuzz_question) ? buildaskkit_write_question(&fuzz_again, &fuzz_question) : refused;
        case 1:
            return buildask_order_read(input, &fuzz_order) ? buildaskkit_write_order(&fuzz_again, &fuzz_order) : refused;
        default:
            return buildask_answer_read(input, &fuzz_answer) ? buildaskkit_write_answer(&fuzz_again, &fuzz_answer) : refused;
    }
}

static bool fuzz_taken(core_str_t input, uint32_t record) {
    core_str_t back;
    memset(&fuzz_question, 0, sizeof fuzz_question);
    memset(&fuzz_order, 0, sizeof fuzz_order);
    memset(&fuzz_answer, 0, sizeof fuzz_answer);
    back = fuzz_read(input, record);
    fuzz_require(back.len == 0u || core_str_eq(back, input));
    if (back.len == 0u) {
        fuzz_require(fuzz_question.parts == 0u && fuzz_order.question.parts == 0u && fuzz_answer.verdict == 0u);
    }
    return back.len > 0u;
}

static core_str_t fuzz_sample(uint32_t record) {
    buildaskkit_order(&fuzz_order);
    if (record == 0u) {
        return buildaskkit_write_question(&fuzz_text, &fuzz_order.question);
    }
    if (record == 1u) {
        return buildaskkit_write_order(&fuzz_text, &fuzz_order);
    }
    fuzz_require(buildaskkit_write_question(&fuzz_text, &fuzz_order.question).len > 0u);
    buildaskkit_full(&fuzz_answer, &fuzz_order.question);
    return buildaskkit_write_answer(&fuzz_text, &fuzz_answer);
}

static void fuzz_changed(core_str_t input, uint32_t record) {
    core_str_t sample = fuzz_sample(record);
    fuzz_require(sample.len > 0u && sample.len < sizeof fuzz_bytes);
    memcpy(fuzz_bytes, sample.ptr, sample.len);
    fuzz_require(fuzz_taken((core_str_t){fuzz_bytes, sample.len}, record));
    for (size_t place = 0; place + 2u < input.len; place += 3u) {
        size_t spot = ((size_t)(uint8_t)input.ptr[place] << 8 | (uint8_t)input.ptr[place + 1u]) % sample.len;
        fuzz_bytes[spot] = input.ptr[place + 2u];
        (void)fuzz_taken((core_str_t){fuzz_bytes, sample.len}, record);
    }
}

static uint64_t fuzz_count(core_str_t input, size_t place) {
    return place < input.len ? (uint8_t)input.ptr[place] % 5u : 3u;
}

static uint64_t fuzz_pairs(core_str_t input, size_t place) {
    return place < input.len ? (uint8_t)input.ptr[place] % 13u : 3u;
}

static void fuzz_ask(core_str_t input, buildask_question *question) {
    static const char *const names[] = {"", "//lib/b:b_test", "//lib/b:b_test //lib/d:d_test", BUILDASKKIT_REQUIRED,
                                        BUILDASKKIT_REQUIRED " //lib/d:d_test"};
    const char *asked = names[fuzz_count(input, 9)];
    buildaskkit_question(question);
    question->kind = (uint32_t)fuzz_count(input, 0) % BUILDASK_WHOLE + 1u;
    question->use = (uint32_t)fuzz_count(input, 1) % BUILDASK_LAND + 1u;
    question->engine = fuzz_count(input, 2) == 0u ? buildaskkit_digest(BUILDASKKIT_QUICK) : question->engine;
    question->targets = core_str_from_cstr(asked);
    question->parts = question->targets.len > 0u && fuzz_count(input, 10) == 0u ? 2u : 1u;
    question->required = fuzz_count(input, 11) == 0u ? buildaskkit_sum(asked) : question->required;
    question->store = fuzz_count(input, 12) == 0u ? BUILDASK_STORE_NONE : BUILDASK_STORE_ANY;
    question->modes = (uint32_t)fuzz_pairs(input, 14) % 7u + 1u;
    fuzz_require(buildaskkit_write_question(&fuzz_text, question).len > 0u);
}

static uint64_t fuzz_names(core_str_t names) {
    uint64_t count = names.len > 0u ? 1u : 0u;
    for (size_t place = 0; place < names.len; place++) {
        count += names.ptr[place] == ' ' ? 1u : 0u;
    }
    return count;
}

static bool fuzz_names_fit(const buildask_question *question) {
    return question->parts > 1u && core_str_find(question->targets, core_str_from_cstr("//lib/d")) == CORE_NPOS;
}

static void fuzz_green(const buildask_question *question) {
    buildask_digest list = buildaskkit_sum(BUILDASKKIT_REQUIRED);
    bool listed = memcmp(&list, &question->required, sizeof list) == 0;
    fuzz_require(fuzz_answer.red == 0u && fuzz_answer.required > 0u && fuzz_answer.covered == fuzz_answer.required);
    fuzz_require(fuzz_answer.required >= fuzz_names(question->targets) * buildaskkit_modes(question->modes));
    fuzz_require(fuzz_answer.checks[0].why != BUILDASK_TRIAL);
    fuzz_require(question->store == BUILDASK_STORE_ANY || fuzz_answer.stored == 0u);
    fuzz_require(listed || (question->use == BUILDASK_LOOK && question->parts == 1u));
    if (question->use == BUILDASK_LAND) {
        fuzz_require(question->kind != BUILDASK_FOLDER && fuzz_answer.engine_class == BUILDASK_JUDGE);
        fuzz_require(fuzz_answer.required == (question->targets.len > 0u ? fuzz_names(question->targets) : 3u) * buildaskkit_modes(question->modes));
        fuzz_require(question->targets.len == 0u || fuzz_names_fit(question));
    }
}

static void fuzz_judge(core_str_t input) {
    buildask_question question;
    buildask_judged judged;
    buildask_judged again;
    fuzz_ask(input, &question);
    buildaskkit_answer(&fuzz_answer, &question);
    fuzz_answer.required = fuzz_pairs(input, 3);
    fuzz_answer.covered = fuzz_pairs(input, 4);
    fuzz_answer.red = fuzz_count(input, 5) == 0u ? 1u : 0u;
    fuzz_answer.ran = fuzz_pairs(input, 6);
    fuzz_answer.verdict = (uint32_t)fuzz_count(input, 7) % BUILDASK_MACHINE_FAULT + 1u;
    fuzz_answer.stored = fuzz_pairs(input, 13);
    fuzz_answer.checks[0].why = (uint32_t)fuzz_count(input, 8) % BUILDASK_DRAWN + 1u;
    judged = buildask_judge(&fuzz_answer, &question, &buildaskkit_rules);
    fuzz_require((judged.reason != BUILDASK_NO_REASON) == (judged.verdict == BUILDASK_NOT_PROVEN));
    again = buildaskkit_judge_by_digest(&fuzz_answer, &question);
    fuzz_require(judged.verdict == again.verdict && judged.reason == again.reason);
    if (judged.verdict == BUILDASK_GREEN) {
        fuzz_green(&question);
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    core_str_t input = {size == 0u ? "" : (const char *)data, size};
    for (uint32_t record = 0; record < FUZZ_RECORDS; record++) {
        (void)fuzz_taken(input, record);
        fuzz_changed(input, record);
    }
    fuzz_judge(input);
    return 0;
}
