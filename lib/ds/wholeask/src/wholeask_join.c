#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/ds/wholeask/src/wholeask_internal.h"
#include "lib/ds/wholeask/wholeask.h"

typedef struct told {
    core_str_t lists[BUILDASK_PARTS];
    uint32_t modes[BUILDASK_PARTS];
} told;

uint32_t wholeask_mode_count(uint32_t modes) {
    uint32_t count = 0;
    for (uint32_t rest = modes; rest != 0; rest &= rest - 1u) count++;
    return count;
}

static bool same_digests(const buildask_question *part, const buildask_question *whole) {
    static const size_t places[] = {offsetof(buildask_question, tree),   offsetof(buildask_question, against), offsetof(buildask_question, required),
                                    offsetof(buildask_question, engine), offsetof(buildask_question, image),   offsetof(buildask_question, policy)};
    for (size_t index = 0; index < sizeof places / sizeof places[0]; index++) {
        if (memcmp((const char *)part + places[index], (const char *)whole + places[index], BUILDASK_DIGEST_BYTES) != 0) return false;
    }
    return true;
}

static bool belongs(const buildask_question *part, const buildask_question *whole) {
    bool form = part->kind == whole->kind && part->use == whole->use && part->store == whole->store && (part->modes & ~whole->modes) == 0;
    bool limits = part->wall_limit_ms == whole->wall_limit_ms && part->memory_limit_bytes == whole->memory_limit_bytes;
    return form && limits && core_str_eq(part->project, whole->project) && same_digests(part, whole);
}

static buildask_judged not_proven(buildask_reason reason) {
    return (buildask_judged){BUILDASK_NOT_PROVEN, reason};
}

static buildask_judged judge_part(const wholeask_case *given, const wholeask_cut *cut, uint32_t part, const buildask_answer *answer) {
    const buildask_question *question = &cut->questions[part];
    if (question->part != part + 1u || question->parts != cut->parts) return not_proven(BUILDASK_OTHER_QUESTION);
    if (!belongs(question, given->question)) return not_proven(BUILDASK_OTHER_QUESTION);
    if (answer == NULL) return not_proven(BUILDASK_NOT_COVERED);
    return buildask_judge(answer, question, given->rules);
}

static uint32_t weight_of(buildask_judged judged) {
    static const uint32_t weights[] = {[BUILDASK_GREEN] = 0, [BUILDASK_MACHINE_FAULT] = 1, [BUILDASK_NOT_PROVEN] = 2, [BUILDASK_RED] = 3};
    return weights[judged.verdict];
}

static uint32_t modes_told(told *parts, core_str_t name) {
    uint32_t modes = 0;
    for (uint32_t part = 0; part < BUILDASK_PARTS; part++) {
        core_str_t rest = parts->lists[part];
        core_str_t first = wholeask_next(&rest);
        if (parts->lists[part].len == 0 || !core_str_eq(first, name)) continue;
        parts->lists[part] = rest;
        modes |= parts->modes[part];
    }
    return modes;
}

static wholeask_missing missing_of(const wholeask_case *given, told *parts) {
    wholeask_missing missing = {.pairs = 0};
    core_str_t rest = given->rules->required;
    while (rest.len > 0) {
        core_str_t name = wholeask_next(&rest);
        uint32_t modes = given->question->modes & ~modes_told(parts, name);
        if (modes != 0 && missing.pairs == 0) missing = (wholeask_missing){name, modes, 0};
        missing.pairs += wholeask_mode_count(modes);
    }
    return missing;
}

static void begin(const wholeask_case *given, buildask_answer *into) {
    const buildask_question *question = given->question;
    core_str_t asked = question->targets.len > 0 ? question->targets : given->rules->required;
    memset(into, 0, sizeof *into);
    into->key = question->key;
    into->asker = question->asker;
    into->engine = question->engine;
    into->verdict = BUILDASK_NOT_PROVEN;
    into->required = wholeask_count(asked) * wholeask_mode_count(question->modes);
}

static buildask_reason refused(const wholeask_case *given, const wholeask_cut *cut) {
    buildask_reason reason = buildask_check(given->question, given->rules);
    if (reason != BUILDASK_NO_REASON) return reason;
    return wholeask_is_whole(given->question) && cut->parts != 0 && cut->parts <= BUILDASK_PARTS ? BUILDASK_NO_REASON : BUILDASK_OTHER_QUESTION;
}

static wholeask_joined join_one(const wholeask_case *given, const buildask_answer *answer, buildask_answer *into) {
    wholeask_joined joined = {.judged = not_proven(BUILDASK_NOT_COVERED)};
    if (answer == NULL) return joined;
    *into = *answer;
    joined.judged = buildask_judge(answer, given->question, given->rules);
    return joined;
}

static wholeask_joined join_all(const wholeask_case *given, const wholeask_cut *cut, const wholeask_answers *answers, buildask_answer *into) {
    wholeask_joined joined = {.judged = {BUILDASK_GREEN, BUILDASK_NO_REASON}};
    buildask_judged judged[BUILDASK_PARTS] = {{BUILDASK_GREEN, BUILDASK_NO_REASON}};
    told parts = {.modes = {0}};
    uint64_t in_set = 0;
    for (uint32_t part = 0; part < cut->parts; part++) {
        judged[part] = judge_part(given, cut, part, answers->parts[part]);
        if (weight_of(judged[part]) > weight_of(joined.judged)) joined.judged = judged[part];
        if (!wholeask_counts(judged[part])) continue;
        parts.lists[part] = cut->questions[part].targets;
        parts.modes[part] = cut->questions[part].modes;
    }
    wholeask_sum(answers, judged, cut->parts, into);
    joined.missing = missing_of(given, &parts);
    in_set = into->required - joined.missing.pairs;
    into->covered = into->covered < in_set ? into->covered : in_set;
    if (joined.judged.verdict == BUILDASK_GREEN && into->covered != into->required) joined.judged = not_proven(BUILDASK_NOT_COVERED);
    into->verdict = joined.judged.verdict;
    return joined;
}

wholeask_joined wholeask_join(const wholeask_case *given, const wholeask_cut *cut, const wholeask_answers *answers, buildask_answer *into) {
    wholeask_joined joined = {.judged = {BUILDASK_NOT_PROVEN, BUILDASK_NO_REASON}};
    begin(given, into);
    if (cut->parts == 1u) return join_one(given, answers->parts[0], into);
    joined.judged.reason = refused(given, cut);
    return joined.judged.reason == BUILDASK_NO_REASON ? join_all(given, cut, answers, into) : joined;
}
