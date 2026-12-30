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
    [BUILDASK_NOT_FRESH] = "a stored result for a fresh build",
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

static bool buildask_names_itself(const buildask_question *question) {
    buildask_digest names;
    return question->use == BUILDASK_LOOK && question->parts == 1u && sha256_of(question->targets.ptr, question->targets.len, names.bytes)
        && buildask_digest_same(&names, &question->required);
}

static bool buildask_only_names(const buildask_question *question) {
    return question->use == BUILDASK_LOOK && question->kind != BUILDASK_WHOLE;
}

static uint64_t buildask_mode_count(uint32_t modes) {
    uint64_t count = 0;
    for (uint32_t mode = BUILDASK_RELEASE; mode <= BUILDASK_FUZZ; mode <<= 1u) {
        count += (modes & mode) != 0u ? 1u : 0u;
    }
    return count;
}

static bool buildask_names_fit(const buildask_question *question, const buildask_list *list) {
    bool built_itself = question->use == BUILDASK_LAND && question->parts == 1u;
    return question->targets.len == 0u || (list->names_held && !built_itself);
}

static buildask_reason buildask_names_refused(const buildask_question *question, const buildask_list *list) {
    bool only_names = buildask_only_names(question);
    if (question->kind == BUILDASK_REQUIRED) {
        return BUILDASK_NO_REASON;
    }
    if (buildask_names_itself(question)) {
        return only_names && question->targets.len == 0u ? BUILDASK_NOTHING_REQUIRED : BUILDASK_NO_REASON;
    }
    if (only_names || !buildask_digest_set(&question->required) || !buildask_digest_same(&list->digest, &question->required)) {
        return BUILDASK_FEWER_TARGETS;
    }
    return buildask_names_fit(question, list) ? BUILDASK_NO_REASON : BUILDASK_FEWER_TARGETS;
}

static buildask_reason buildask_refused(const buildask_question *question, const buildask_rules *rules, const buildask_list *list) {
    if (!buildask_digest_same(&question->image, &rules->image)) {
        return BUILDASK_OTHER_IMAGE;
    }
    if (buildask_engine_row(rules, &question->engine) == NULL) {
        return BUILDASK_OTHER_ENGINE;
    }
    return buildask_names_refused(question, list);
}

static buildask_list buildask_list_of(const buildask_question *question, core_str_t required) {
    buildask_list list = {.pairs = buildask_list_count(required) * buildask_mode_count(question->modes)};
    if (!sha256_of(required.ptr, required.len, list.digest.bytes)) {
        return (buildask_list){.pairs = 0};
    }
    list.names_held = question->parts > 1u ? buildask_list_holds(required, question->targets) : buildask_list_holds(question->targets, required);
    return list;
}

buildask_reason buildask_check(const buildask_question *question, const buildask_rules *rules) {
    buildask_list list = buildask_list_of(question, rules->required);
    return buildask_refused(question, rules, &list);
}

static buildask_reason buildask_foreign(const buildask_answer *answer, const buildask_question *question, uint32_t engine_class) {
    if (!buildask_digest_same(&answer->key, &question->key)) {
        return BUILDASK_OTHER_QUESTION;
    }
    if (!buildask_digest_same(&answer->engine, &question->engine)) {
        return BUILDASK_OTHER_ENGINE;
    }
    if (answer->engine_class != engine_class) {
        return BUILDASK_OTHER_CLASS;
    }
    return question->store == BUILDASK_STORE_ANY || answer->stored == 0u ? BUILDASK_NO_REASON : BUILDASK_NOT_FRESH;
}

static buildask_reason buildask_no_landing(const buildask_question *question, uint32_t engine_class) {
    if (question->use == BUILDASK_LOOK) {
        return BUILDASK_NO_REASON;
    }
    if (engine_class != BUILDASK_JUDGE) {
        return BUILDASK_QUICK_FOR_LANDING;
    }
    return question->kind == BUILDASK_FOLDER ? BUILDASK_FOLDER_FOR_LANDING : BUILDASK_NO_REASON;
}

static buildask_reason buildask_unfit(const buildask_answer *answer, const buildask_question *question, const buildask_rules *rules,
                                      const buildask_list *list) {
    const buildask_engine *row = buildask_engine_row(rules, &question->engine);
    buildask_reason reason = buildask_refused(question, rules, list);
    if (reason != BUILDASK_NO_REASON || row == NULL) {
        return reason;
    }
    reason = buildask_foreign(answer, question, row->engine_class);
    return reason == BUILDASK_NO_REASON ? buildask_no_landing(question, row->engine_class) : reason;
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

static bool buildask_counted_right(uint64_t counted, const buildask_question *question, const buildask_list *list) {
    uint64_t named = buildask_list_count(question->targets) * buildask_mode_count(question->modes);
    if (question->kind == BUILDASK_REQUIRED) {
        return true;
    }
    if (buildask_names_itself(question)) {
        return counted >= named;
    }
    return counted == (named > 0u ? named : list->pairs);
}

static buildask_reason buildask_count_gap(const buildask_answer *answer, const buildask_question *question, const buildask_list *list) {
    if (answer->required == 0u) {
        return BUILDASK_NOTHING_REQUIRED;
    }
    if (!buildask_counted_right(answer->required, question, list)) {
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

static buildask_reason buildask_gap(const buildask_answer *answer, const buildask_question *question, const buildask_list *list) {
    buildask_reason counted = buildask_count_gap(answer, question, list);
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

buildask_judged buildask_judge_by_digest(const buildask_answer *answer, const buildask_question *question, const buildask_rules *rules,
                                         const buildask_list *list) {
    buildask_reason reason = buildask_unfit(answer, question, rules, list);
    if (reason != BUILDASK_NO_REASON) {
        return (buildask_judged){BUILDASK_NOT_PROVEN, reason};
    }
    if (answer->verdict == BUILDASK_MACHINE_FAULT) {
        return (buildask_judged){BUILDASK_MACHINE_FAULT, BUILDASK_NO_REASON};
    }
    if (answer->red > 0u || buildask_check_said(answer, BUILDASK_CHECK_RED)) {
        return (buildask_judged){BUILDASK_RED, BUILDASK_NO_REASON};
    }
    reason = buildask_gap(answer, question, list);
    return (buildask_judged){reason == BUILDASK_NO_REASON ? BUILDASK_GREEN : BUILDASK_NOT_PROVEN, reason};
}

buildask_judged buildask_judge(const buildask_answer *answer, const buildask_question *question, const buildask_rules *rules) {
    buildask_list list = buildask_list_of(question, rules->required);
    return buildask_judge_by_digest(answer, question, rules, &list);
}
