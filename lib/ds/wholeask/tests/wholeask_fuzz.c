#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/ds/wholeask/tests/wholeask_kit.h"
#include "lib/ds/wholeask/wholeask.h"

enum { MOST_TARGETS = 12, MODES = 3 };

typedef enum fuzz_change {
    NOTHING = 0,
    NO_ANSWER,
    MACHINE_FAULT,
    ONE_RED,
    COVERED_LESS,
    NO_CHECKS,
    RED_CHECK,
    OTHER_TREE,
    TARGET_LESS,
    RAN_MOST,
    MODE_LESS,
    ALL_TARGETS,
    CHANGES
} fuzz_change;

typedef struct fuzz_input {
    const uint8_t *data;
    size_t size;
    size_t place;
} fuzz_input;

static uint8_t g_told[MOST_TARGETS][MODES];
static fuzz_change g_changes[BUILDASK_PARTS];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static uint32_t draw(fuzz_input *input, uint32_t most) {
    uint32_t byte = input->place < input->size ? input->data[input->place] : 0;
    input->place++;
    return byte % most;
}

static void tell(const wholeask_kit *kit, uint32_t part) {
    core_str_t words = wholeask_kit_words(kit, part);
    while (words.len > 0) {
        uint64_t number = wholeask_kit_next(&words);
        require(number < kit->given.count);
        for (uint32_t mode = 0; mode < MODES; mode++) {
            if ((kit->cut.questions[part].modes >> mode & 1u) != 0) g_told[number][mode]++;
        }
    }
}

static uint32_t pairs_told(const wholeask_kit *kit) {
    uint32_t pairs = 0;
    for (uint32_t index = 0; index < kit->given.count; index++) {
        for (uint32_t mode = 0; mode < MODES; mode++) pairs += g_told[index][mode] != 0 ? 1u : 0u;
    }
    return pairs;
}

static void check_cut(const wholeask_kit *kit) {
    memset(g_told, 0, sizeof g_told);
    for (uint32_t part = 0; part < kit->cut.parts; part++) tell(kit, part);
    for (uint32_t index = 0; index < kit->given.count; index++) {
        for (uint32_t mode = 0; mode < MODES; mode++) require(g_told[index][mode] == 1u);
    }
}

static bool take_last(core_str_t *targets) {
    size_t end = targets->len;
    while (end > 0 && targets->ptr[end - 1u] != ' ') end--;
    if (end == 0) return false;
    targets->len = end - 1u;
    return true;
}

static bool change_question(wholeask_kit *kit, uint32_t part, fuzz_change change) {
    buildask_question *question = &kit->cut.questions[part];
    if (change == OTHER_TREE) question->tree.bytes[0] ^= 8u;
    if (change == MODE_LESS) question->modes &= ~(1u << part);
    if (change == TARGET_LESS && !take_last(&question->targets)) return false;
    if (change == ALL_TARGETS && kit->cut.parts == 1u) return false;
    if (change == ALL_TARGETS) question->targets = kit->rules.required;
    require(wholeask_kit_key(question));
    wholeask_kit_answer(kit, part);
    return true;
}

static void change_answer(wholeask_kit *kit, uint32_t part, fuzz_change change) {
    buildask_answer *answer = &kit->parts[part];
    if (change == NO_ANSWER) kit->answers.parts[part] = NULL;
    if (change == MACHINE_FAULT) answer->verdict = BUILDASK_MACHINE_FAULT;
    if (change == ONE_RED) wholeask_kit_red(answer, 1, "r1");
    if (change == COVERED_LESS) answer->covered--;
    if (change == NO_CHECKS) answer->check_count = 0;
    if (change == RAN_MOST) answer->ran = UINT64_MAX;
    if (change != RED_CHECK) return;
    answer->verdict = BUILDASK_RED;
    answer->check_count = 1;
    answer->checks[0] = wholeask_kit_check("structure", BUILDASK_CHECK_RED);
}

static bool is_red(fuzz_change change) {
    return change == ONE_RED || change == RED_CHECK;
}

static bool counts(uint32_t part, fuzz_change change) {
    bool answered = change != NO_ANSWER && change != MACHINE_FAULT && change != COVERED_LESS && change != OTHER_TREE;
    return answered && (change != NO_CHECKS || part != 0);
}

static void check_join(wholeask_kit *kit) {
    bool red = false;
    bool all = true;
    uint64_t pairs = (uint64_t)kit->given.count * MODES;
    buildask_verdict verdict = wholeask_kit_join(kit).verdict;
    memset(g_told, 0, sizeof g_told);
    for (uint32_t part = 0; part < kit->cut.parts; part++) {
        bool counted = counts(part, g_changes[part]);
        if (counted) tell(kit, part);
        red = red || is_red(g_changes[part]);
        all = all && counted;
    }
    require(kit->agreed);
    require((verdict == BUILDASK_RED) == red);
    require((verdict == BUILDASK_GREEN) == (!red && all && pairs_told(kit) == pairs));
    if (kit->cut.parts == 1u) return;
    require(kit->into.required == pairs && kit->into.covered <= pairs_told(kit));
    require(kit->joined.missing.pairs == pairs - pairs_told(kit));
    require((kit->joined.missing.name.len == 0) == (kit->joined.missing.pairs == 0));
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    fuzz_input input = {data, size, 0};
    wholeask_time times[MOST_TARGETS] = {{0, 0}};
    uint32_t count = 1u + draw(&input, MOST_TARGETS);
    uint32_t parts = 1u + draw(&input, BUILDASK_PARTS);
    for (uint32_t index = 0; index < count; index++) {
        times[index].expected_ms = draw(&input, UINT8_MAX + 1u);
        times[index].modes = 1u + draw(&input, WHOLEASK_KIT_ALL_MODES);
    }
    wholeask_kit *kit = wholeask_kit_case(times, count);
    require(kit != NULL);
    if (kit == NULL) return 0;
    require(wholeask_kit_cut(kit, parts) == (count >= parts));
    if (count < parts) return 0;
    check_cut(kit);
    for (uint32_t part = 0; part < parts; part++) {
        fuzz_change change = (fuzz_change)draw(&input, CHANGES);
        g_changes[part] = change_question(kit, part, change) ? change : NOTHING;
        change_answer(kit, part, g_changes[part]);
    }
    check_join(kit);
    return 0;
}
