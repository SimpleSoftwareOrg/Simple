#include "lib/ds/proofrule/proofrule.h"

#include <stdbool.h>
#include <stdint.h>

typedef proofrule_answer (*step_rule)(const proofrule_question *question);

typedef struct step {
    uint32_t part;
    step_rule judge;
} step;

static bool is_run(const proofrule_run *run) {
    if (run->where < PROOFRULE_BROKEN || run->where > PROOFRULE_GOOD) return false;
    return run->said >= PROOFRULE_RED && run->said <= PROOFRULE_MACHINE_FAILED && run->tree != 0;
}

static bool is_asked_well(const proofrule_question *question) {
    uint32_t red_parts = PROOFRULE_PART_BROKEN | PROOFRULE_PART_TAKEN_OUT;
    if (question->asked == 0 || question->asked > PROOFRULE_ALL_PARTS) return false;
    if ((question->asked & red_parts) != 0 && question->expected == 0) return false;
    return (question->asked & PROOFRULE_PART_QUIET) == 0 || question->versions != 0;
}

static bool is_question(const proofrule_question *question) {
    if (question->count > PROOFRULE_RUNS || question->find_count > PROOFRULE_FINDS || !is_asked_well(question)) return false;
    for (uint32_t index = 0; index < question->count; index++) {
        if (!is_run(&question->runs[index])) return false;
    }
    return true;
}

static proofrule_answer refuse(proofrule_reason reason, uint32_t part, uint64_t tree) {
    return (proofrule_answer){.reason = reason, .part = part, .tree = tree};
}

static proofrule_answer too_few(uint32_t part, uint32_t seen, uint32_t needed) {
    return (proofrule_answer){.reason = PROOFRULE_TOO_FEW, .part = part, .seen = seen, .needed = needed};
}

static bool is_find(const proofrule_question *question, uint64_t tree) {
    for (uint32_t index = 0; index < question->find_count; index++) {
        if (question->finds[index] == tree) return true;
    }
    return false;
}

static bool counts(const proofrule_question *question, uint32_t index) {
    const proofrule_run *run = &question->runs[index];
    if (run->said == PROOFRULE_MACHINE_FAILED) return false;
    return run->where != PROOFRULE_GOOD || !is_find(question, run->tree);
}

static uint32_t first_on_tree(const proofrule_question *question, uint32_t index) {
    for (uint32_t earlier = 0; earlier < index; earlier++) {
        if (question->runs[earlier].tree == question->runs[index].tree && counts(question, earlier)) return earlier;
    }
    return index;
}

static bool say_the_same(const proofrule_run *one, const proofrule_run *other) {
    if (one->said != other->said) return false;
    return one->said != PROOFRULE_RED || one->key == other->key;
}

static proofrule_answer judge_steady(const proofrule_question *question) {
    for (uint32_t index = 0; index < question->count; index++) {
        const proofrule_run *run = &question->runs[index];
        if (!counts(question, index)) continue;
        if (say_the_same(&question->runs[first_on_tree(question, index)], run)) continue;
        return refuse(PROOFRULE_UNSTEADY, PROOFRULE_PART_STEADY, run->tree);
    }
    return (proofrule_answer){.reason = PROOFRULE_PROVEN};
}

static proofrule_reason judge_run(const proofrule_question *question, const proofrule_run *run) {
    if (run->said == PROOFRULE_DID_NOT_BUILD) return PROOFRULE_NOT_BUILT;
    if (run->where == PROOFRULE_REPAIRED) return run->said == PROOFRULE_GREEN ? PROOFRULE_PROVEN : PROOFRULE_NOT_GREEN;
    if (run->said != PROOFRULE_RED) return PROOFRULE_NOT_RED;
    return run->key == question->expected ? PROOFRULE_PROVEN : PROOFRULE_OTHER_FINDING;
}

static proofrule_answer judge_trees(const proofrule_question *question, proofrule_where where, uint32_t part) {
    bool any = false;
    for (uint32_t index = 0; index < question->count; index++) {
        const proofrule_run *run = &question->runs[index];
        proofrule_reason reason;
        if (run->where != where || !counts(question, index)) continue;
        reason = judge_run(question, run);
        if (reason != PROOFRULE_PROVEN) return refuse(reason, part, run->tree);
        any = true;
    }
    return any ? (proofrule_answer){.reason = PROOFRULE_PROVEN} : too_few(part, 0, 1);
}

static proofrule_answer judge_broken(const proofrule_question *question) {
    return judge_trees(question, PROOFRULE_BROKEN, PROOFRULE_PART_BROKEN);
}

static proofrule_answer judge_repaired(const proofrule_question *question) {
    return judge_trees(question, PROOFRULE_REPAIRED, PROOFRULE_PART_REPAIRED);
}

static proofrule_answer judge_taken_out(const proofrule_question *question) {
    return judge_trees(question, PROOFRULE_TAKEN_OUT, PROOFRULE_PART_TAKEN_OUT);
}

static uint32_t repeats_of(const proofrule_question *question, uint32_t index) {
    const proofrule_run *run = &question->runs[index];
    uint32_t seen = 0;
    if (!counts(question, index) || first_on_tree(question, index) != index) return 0;
    if (run->said != PROOFRULE_RED && run->said != PROOFRULE_GREEN) return 0;
    for (uint32_t later = index; later < question->count; later++) {
        if (question->runs[later].tree == run->tree && counts(question, later)) seen++;
    }
    return seen;
}

static proofrule_answer judge_repeats(const proofrule_question *question) {
    uint32_t most = 0;
    for (uint32_t index = 0; index < question->count; index++) {
        uint32_t seen = repeats_of(question, index);
        if (seen > most) most = seen;
    }
    if (most < PROOFRULE_REPEATS) return too_few(PROOFRULE_PART_STEADY, most, PROOFRULE_REPEATS);
    return (proofrule_answer){.reason = PROOFRULE_PROVEN, .repeats = most};
}

static bool is_new_version(const proofrule_question *question, uint32_t index) {
    for (uint32_t earlier = 0; earlier < index; earlier++) {
        const proofrule_run *run = &question->runs[earlier];
        if (run->tree != question->runs[index].tree) continue;
        if (run->where == PROOFRULE_GOOD && run->said != PROOFRULE_MACHINE_FAILED) return false;
    }
    return true;
}

static uint32_t finds_seen(const proofrule_question *question) {
    uint32_t seen = 0;
    for (uint32_t index = 0; index < question->count; index++) {
        const proofrule_run *run = &question->runs[index];
        if (run->where != PROOFRULE_GOOD || run->said == PROOFRULE_MACHINE_FAILED) continue;
        if (is_find(question, run->tree) && is_new_version(question, index)) seen++;
    }
    return seen;
}

static uint32_t versions_needed(uint32_t versions, uint32_t finds) {
    uint32_t left = versions > finds ? versions - finds : 0;
    if (left < PROOFRULE_FEWEST_VERSIONS) return PROOFRULE_FEWEST_VERSIONS;
    return left < PROOFRULE_VERSIONS ? left : PROOFRULE_VERSIONS;
}

static proofrule_answer judge_quiet(const proofrule_question *question) {
    uint32_t needed = versions_needed(question->versions, finds_seen(question));
    uint32_t seen = 0;
    for (uint32_t index = 0; index < question->count; index++) {
        const proofrule_run *run = &question->runs[index];
        if (run->where != PROOFRULE_GOOD || !counts(question, index)) continue;
        if (run->said == PROOFRULE_RED) return refuse(PROOFRULE_NOT_GREEN, PROOFRULE_PART_QUIET, run->tree);
        if (run->said == PROOFRULE_GREEN && is_new_version(question, index)) seen++;
    }
    if (seen < needed) return too_few(PROOFRULE_PART_QUIET, seen, needed);
    return (proofrule_answer){.reason = PROOFRULE_PROVEN, .quiet_versions = seen};
}

static proofrule_answer walk(const proofrule_question *question) {
    static const step steps[] = {
        {PROOFRULE_PART_STEADY, judge_steady},       {PROOFRULE_PART_BROKEN, judge_broken},  {PROOFRULE_PART_REPAIRED, judge_repaired},
        {PROOFRULE_PART_TAKEN_OUT, judge_taken_out}, {PROOFRULE_PART_STEADY, judge_repeats}, {PROOFRULE_PART_QUIET, judge_quiet},
    };
    proofrule_answer proven = {.reason = PROOFRULE_PROVEN};
    for (uint32_t index = 0; index < sizeof steps / sizeof steps[0]; index++) {
        proofrule_answer found;
        if ((question->asked & steps[index].part) == 0) continue;
        found = steps[index].judge(question);
        if (found.reason != PROOFRULE_PROVEN) return found;
        proven.repeats += found.repeats;
        proven.quiet_versions += found.quiet_versions;
    }
    return proven;
}

proofrule_answer proofrule_judge(const proofrule_question *question) {
    proofrule_answer answer;
    if (!is_question(question)) return (proofrule_answer){.reason = PROOFRULE_NO_QUESTION};
    answer = walk(question);
    answer.left_out = PROOFRULE_ALL_PARTS & ~question->asked;
    return answer;
}
