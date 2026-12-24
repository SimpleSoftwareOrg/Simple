#include "lib/fmt/buildask/src/buildask_fields.h"
#include "lib/fmt/buildask/src/buildask_list.h"
#include "lib/fmt/sha256/sha256.h"

static const char *const buildask_reasons[BUILDASK_REASONS] = {
    [BUILDASK_NO_REASON] = "",
    [BUILDASK_OTHER_IMAGE] = "another image than the rules name",
    [BUILDASK_OTHER_ENGINE] = "another engine than the rules name",
    [BUILDASK_FEWER_TARGETS] = "not the targets the rules require",
    [BUILDASK_OTHER_QUESTION] = "the answer to another question",
    [BUILDASK_OTHER_CLASS] = "another class of engine than the rules say",
    [BUILDASK_QUICK_FOR_LANDING] = "a quick engine decides no landing",
    [BUILDASK_FOLDER_FOR_LANDING] = "a folder alone decides no landing",
    [BUILDASK_NOTHING_TOUCHED] = "nothing touched",
    [BUILDASK_NOTHING_REQUIRED] = "nothing required",
    [BUILDASK_NOT_COVERED] = "something required did not run",
    [BUILDASK_CHECK_MISSING] = "a check did not run",
    [BUILDASK_NOT_CLAIMED] = "the engine itself does not say green",
};

const char *buildask_reason_text(buildask_reason reason) {
    return (uint32_t)reason < BUILDASK_REASONS ? buildask_reasons[reason] : "";
}

static const buildask_engine *buildask_engine_row(const buildask_rules *rules, const buildask_digest *engine) {
    for (size_t row = 0; row < rules->engine_count; row++) {
        if (buildask_digest_same(&rules->engines[row].engine, engine)) {
            return &rules->engines[row];
        }
    }
    return NULL;
}

static bool buildask_targets_enough(const buildask_question *question, const buildask_rules *rules) {
    buildask_digest required;
    if (question->kind == BUILDASK_REQUIRED) {
        return true;
    }
    if (!sha256_of(rules->required.ptr, rules->required.len, required.bytes) || !buildask_digest_same(&required, &question->required)) {
        return false;
    }
    if (question->parts > 1u) {
        return buildask_list_holds(rules->required, question->targets);
    }
    return question->targets.len == 0u || buildask_list_holds(question->targets, rules->required);
}

buildask_reason buildask_check(const buildask_question *question, const buildask_rules *rules) {
    if (!buildask_digest_same(&question->image, &rules->image)) {
        return BUILDASK_OTHER_IMAGE;
    }
    if (buildask_engine_row(rules, &question->engine) == NULL) {
        return BUILDASK_OTHER_ENGINE;
    }
    return buildask_targets_enough(question, rules) ? BUILDASK_NO_REASON : BUILDASK_FEWER_TARGETS;
}

static buildask_reason buildask_foreign(const buildask_answer *answer, const buildask_question *question, const buildask_rules *rules) {
    const buildask_engine *row = buildask_engine_row(rules, &question->engine);
    buildask_reason refused = buildask_check(question, rules);
    if (refused != BUILDASK_NO_REASON || row == NULL) {
        return refused;
    }
    if (!buildask_digest_same(&answer->key, &question->key)) {
        return BUILDASK_OTHER_QUESTION;
    }
    if (!buildask_digest_same(&answer->engine, &question->engine)) {
        return BUILDASK_OTHER_ENGINE;
    }
    if (answer->engine_class != row->engine_class) {
        return BUILDASK_OTHER_CLASS;
    }
    if (question->use == BUILDASK_LAND && row->engine_class != BUILDASK_JUDGE) {
        return BUILDASK_QUICK_FOR_LANDING;
    }
    return question->use == BUILDASK_LAND && question->kind == BUILDASK_FOLDER ? BUILDASK_FOLDER_FOR_LANDING : BUILDASK_NO_REASON;
}

static bool buildask_check_said(const buildask_answer *answer, buildask_said said) {
    for (uint64_t row = 0; row < answer->check_count; row++) {
        if (answer->checks[row].said == said && answer->checks[row].why != BUILDASK_TRIAL) {
            return true;
        }
    }
    return false;
}

static bool buildask_check_counts(const buildask_answer *answer) {
    for (uint64_t row = 0; row < answer->check_count; row++) {
        if (answer->checks[row].why != BUILDASK_TRIAL) {
            return true;
        }
    }
    return false;
}

static buildask_reason buildask_count_gap(const buildask_answer *answer, const buildask_question *question, const buildask_rules *rules) {
    uint64_t wanted = buildask_list_count(question->targets.len > 0u ? question->targets : rules->required);
    if (answer->required == 0u) {
        return BUILDASK_NOTHING_REQUIRED;
    }
    if (question->kind != BUILDASK_REQUIRED && answer->required != wanted) {
        return BUILDASK_FEWER_TARGETS;
    }
    if (answer->covered != answer->required || (answer->ran < answer->covered && answer->stored < answer->covered - answer->ran)) {
        return BUILDASK_NOT_COVERED;
    }
    return BUILDASK_NO_REASON;
}

static bool buildask_checks_missing(const buildask_answer *answer, const buildask_question *question) {
    bool landing = question->use == BUILDASK_LAND && question->part == 1u;
    return buildask_check_said(answer, BUILDASK_CHECK_DID_NOT_RUN)
        || (!buildask_check_counts(answer) && (landing || answer->not_covered.len == 0u));
}

static buildask_reason buildask_gap(const buildask_answer *answer, const buildask_question *question, const buildask_rules *rules) {
    buildask_reason counted = buildask_count_gap(answer, question, rules);
    if (question->use == BUILDASK_LOOK && question->kind != BUILDASK_REQUIRED && answer->touched == 0u) {
        return BUILDASK_NOTHING_TOUCHED;
    }
    if (counted != BUILDASK_NO_REASON) {
        return counted;
    }
    if (buildask_checks_missing(answer, question)) {
        return BUILDASK_CHECK_MISSING;
    }
    return answer->verdict == BUILDASK_GREEN ? BUILDASK_NO_REASON : BUILDASK_NOT_CLAIMED;
}

buildask_judged buildask_judge(const buildask_answer *answer, const buildask_question *question, const buildask_rules *rules) {
    buildask_reason reason = buildask_foreign(answer, question, rules);
    if (reason != BUILDASK_NO_REASON) {
        return (buildask_judged){BUILDASK_NOT_PROVEN, reason};
    }
    if (answer->verdict == BUILDASK_MACHINE_FAULT) {
        return (buildask_judged){BUILDASK_MACHINE_FAULT, BUILDASK_NO_REASON};
    }
    if (answer->red > 0u || buildask_check_said(answer, BUILDASK_CHECK_RED)) {
        return (buildask_judged){BUILDASK_RED, BUILDASK_NO_REASON};
    }
    reason = buildask_gap(answer, question, rules);
    return (buildask_judged){reason == BUILDASK_NO_REASON ? BUILDASK_GREEN : BUILDASK_NOT_PROVEN, reason};
}
