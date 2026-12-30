#include "lib/ds/wholeask/tests/wholeask_kit.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/ds/wholeask/wholeask.h"
#include "lib/fmt/buildask/buildask.h"
#include "lib/fmt/sha256/sha256.h"

enum { KIT_TREE = 1, KIT_AGAINST, KIT_IMAGE, KIT_OTHER_JUDGE, KIT_JUDGE, KIT_ASKER, KIT_POLICY, KIT_LOG, KIT_VERSION, KIT_QUICK = 40 };
enum { KIT_TEXT_BYTES = WHOLEASK_KIT_LIST_BYTES + 4096, KIT_DIGITS = 5, KIT_THREE_TARGETS = 6, KIT_MACHINE = 5 };

#define KIT_PREFIX "//t:"
#define KIT_DIGEST(seed) {{(seed)}}

static const buildask_engine kit_engines[] = {
    {KIT_DIGEST(KIT_JUDGE), BUILDASK_JUDGE}, {KIT_DIGEST(KIT_OTHER_JUDGE), BUILDASK_JUDGE}, {KIT_DIGEST(KIT_QUICK), BUILDASK_QUICK}};

static wholeask_kit g_kit;
static char g_text[KIT_TEXT_BYTES];

static void put_name(core_buf_t *into, uint64_t number, uint32_t digits) {
    uint64_t scale = 1;
    core_buf_put_str(into, core_str_from_cstr(core_buf_len(into) == 0 ? KIT_PREFIX : " " KIT_PREFIX));
    for (uint32_t zero = KIT_DIGITS; zero < digits; zero++) core_buf_put_char(into, '0');
    for (uint32_t digit = 1; digit < KIT_DIGITS; digit++) scale *= 10u;
    for (; scale > 0; scale /= 10u) core_buf_put_u64(into, number / scale % 10u);
}

bool wholeask_kit_list(wholeask_kit *kit, uint32_t count, uint32_t digits) {
    core_buf_t into;
    if (!core_buf_init(&into, kit->list, sizeof kit->list)) return false;
    for (uint32_t index = 0; index < count; index++) put_name(&into, index, digits);
    kit->given.count = count;
    kit->rules.required = core_buf_str(&into);
    return !core_buf_overflow(&into) && sha256_of(kit->list, kit->rules.required.len, kit->question.required.bytes) && wholeask_kit_key(&kit->question);
}

bool wholeask_kit_key(buildask_question *question) {
    core_buf_t into;
    return core_buf_init(&into, g_text, sizeof g_text) && buildask_question_write(&into, question);
}

static buildask_question kit_question(void) {
    return (buildask_question){
        .project = core_str_from_cstr("simple"),
        .tree = KIT_DIGEST(KIT_TREE),
        .against = KIT_DIGEST(KIT_AGAINST),
        .engine = KIT_DIGEST(KIT_JUDGE),
        .image = KIT_DIGEST(KIT_IMAGE),
        .policy = KIT_DIGEST(KIT_POLICY),
        .part = 1,
        .parts = 1,
        .wall_limit_ms = 600000,
        .memory_limit_bytes = 8000000000,
        .kind = BUILDASK_WHOLE,
        .use = BUILDASK_LAND,
        .modes = WHOLEASK_KIT_ALL_MODES,
        .store = BUILDASK_STORE_ANY,
        .asker = KIT_DIGEST(KIT_ASKER),
    };
}

wholeask_kit *wholeask_kit_case(const wholeask_time *times, uint32_t count) {
    memset(&g_kit, 0, sizeof g_kit);
    g_kit.rules = (buildask_rules){KIT_DIGEST(KIT_IMAGE), kit_engines, sizeof kit_engines / sizeof kit_engines[0], {"", 0}};
    g_kit.question = kit_question();
    if (count > 0) memcpy(g_kit.times, times, count * sizeof times[0]);
    g_kit.given = (wholeask_case){&g_kit.question, &g_kit.rules, g_kit.times, count};
    return wholeask_kit_list(&g_kit, count, KIT_DIGITS) ? &g_kit : NULL;
}

bool wholeask_kit_cut(wholeask_kit *kit, uint32_t parts) {
    if (wholeask_split(&kit->given, parts, &kit->room, &kit->cut) != WHOLEASK_CUT) return false;
    for (uint32_t part = 0; part < parts; part++) {
        if (!wholeask_kit_key(&kit->cut.questions[part])) return false;
        wholeask_kit_answer(kit, part);
    }
    return true;
}

wholeask_kit *wholeask_kit_three(void) {
    wholeask_time times[KIT_THREE_TARGETS];
    for (uint32_t index = 0; index < KIT_THREE_TARGETS; index++) times[index] = (wholeask_time){5, BUILDASK_RELEASE};
    wholeask_kit *kit = wholeask_kit_case(times, KIT_THREE_TARGETS);
    return kit != NULL && wholeask_kit_cut(kit, BUILDASK_PARTS) ? kit : NULL;
}

core_str_t wholeask_kit_words(const wholeask_kit *kit, uint32_t place) {
    core_str_t own = kit->cut.questions[place].targets;
    return own.len > 0 ? own : kit->rules.required;
}

uint64_t wholeask_kit_next(core_str_t *words) {
    core_str_t word = {"", 0};
    uint64_t number = 0;
    core_str_halve(*words, core_str_from_cstr(" "), &word, words);
    for (size_t place = sizeof KIT_PREFIX - 1u; place < word.len; place++) number = number * 10u + (uint64_t)(uint8_t)word.ptr[place] - '0';
    return number;
}

uint64_t wholeask_kit_pairs(const wholeask_kit *kit, uint32_t place) {
    static const uint64_t counts[] = {0, 1, 1, 2, 1, 2, 2, 3};
    uint64_t names = 0;
    for (core_str_t words = wholeask_kit_words(kit, place); words.len > 0; names++) {
        core_str_halve(words, core_str_from_cstr(" "), NULL, &words);
    }
    return names * counts[kit->cut.questions[place].modes % (sizeof counts / sizeof counts[0])];
}

bool wholeask_kit_holds(const wholeask_kit *kit, uint32_t place, const char *digits) {
    core_str_t words = kit->cut.questions[place].targets;
    for (; *digits != '\0' && words.len > 0; digits++) {
        if (wholeask_kit_next(&words) != (uint64_t)(uint8_t)*digits - '0') return false;
    }
    return *digits == '\0' && words.len == 0;
}

buildask_check_row wholeask_kit_check(const char *name, buildask_said said) {
    return (buildask_check_row){core_str_from_cstr(name), KIT_DIGEST(KIT_VERSION), 412, 0, said, BUILDASK_ALWAYS};
}

void wholeask_kit_red(buildask_answer *answer, uint64_t count, const char *name) {
    answer->verdict = BUILDASK_RED;
    answer->red = count;
    for (uint64_t row = 0; row < count && row < BUILDASK_REDS; row++) {
        answer->reds[row] = (buildask_red){core_str_from_cstr(name), core_str_from_cstr("want 3, got 4"), answer->machine};
    }
}

static void put_origin(buildask_answer *answer, const buildask_question *question) {
    answer->key = question->key;
    answer->asker = question->asker;
    answer->engine = question->engine;
    answer->log = (buildask_digest)KIT_DIGEST(KIT_LOG);
    answer->level = BUILDASK_SHARED_MACHINE;
    answer->engine_class = BUILDASK_JUDGE;
    answer->machine = KIT_MACHINE;
}

static void put_costs(buildask_answer *answer, uint64_t pairs) {
    answer->required = pairs;
    answer->covered = pairs;
    answer->ran = pairs;
    answer->waited_ms = 40;
    answer->ended_ms = 61000;
    answer->peak_bytes = 3000;
}

void wholeask_kit_answer(wholeask_kit *kit, uint32_t place) {
    buildask_answer *answer = &kit->parts[place];
    memset(answer, 0, sizeof *answer);
    put_origin(answer, &kit->cut.questions[place]);
    put_costs(answer, wholeask_kit_pairs(kit, place));
    answer->verdict = BUILDASK_GREEN;
    answer->touched = 1;
    answer->touched_names[0] = core_str_from_cstr("f");
    answer->check_count = place == 0 ? 1 : 0;
    answer->checks[0] = wholeask_kit_check("structure", BUILDASK_CHECK_GREEN);
    answer->not_covered = core_str_from_cstr(place == 0 ? "" : "the checks of the gate");
    kit->answers.parts[place] = answer;
}

bool wholeask_kit_ask(wholeask_kit *kit, uint32_t place, const char *digits, uint32_t modes) {
    core_buf_t into;
    if (!core_buf_init(&into, kit->names[place], sizeof kit->names[place])) return false;
    for (; *digits != '\0'; digits++) put_name(&into, (uint64_t)(uint8_t)*digits - '0', KIT_DIGITS);
    kit->cut.questions[place].targets = core_buf_str(&into);
    kit->cut.questions[place].modes = modes;
    if (core_buf_overflow(&into) || !wholeask_kit_key(&kit->cut.questions[place])) return false;
    wholeask_kit_answer(kit, place);
    return true;
}

buildask_judged wholeask_kit_join(wholeask_kit *kit) {
    memset(&kit->into, 0xAA, sizeof kit->into);
    kit->joined = wholeask_join(&kit->given, &kit->cut, &kit->answers, &kit->into);
    kit->agreed = buildask_judge(&kit->into, &kit->question, &kit->rules).verdict == kit->joined.judged.verdict;
    return kit->joined.judged;
}
