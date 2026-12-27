#include <stdio.h>
#include <string.h>

#include "systems/posting/system/tests/posting_kit_checks.h"
#include "systems/posting/system/walks/tests/posting_walk_weekly_kit.h"

static const char WEEKLY_EXP_REJECT_APPROVE[] = "after approve and the steps that follow: the text online is not the approved one";
static const char WEEKLY_WHY_REJECT_APPROVE[] = "waiting names action=approve without the destination-changed warning shown in alerts and show";

static const posting_walk_weekly_known WEEKLY_KNOWN[] = {
    {"nleaJV", WEEKLY_EXP_REJECT_APPROVE, WEEKLY_WHY_REJECT_APPROVE, WALK_RULE_LOST_POST, 0u},
    {"nleaJd", WEEKLY_EXP_REJECT_APPROVE, WEEKLY_WHY_REJECT_APPROVE, WALK_RULE_LOST_POST, 0u},
    {"nleaeV", WEEKLY_EXP_REJECT_APPROVE, WEEKLY_WHY_REJECT_APPROVE, WALK_RULE_LOST_POST, 0u},
    {"nleaed", WEEKLY_EXP_REJECT_APPROVE, WEEKLY_WHY_REJECT_APPROVE, WALK_RULE_LOST_POST, 0u}
};

static size_t posting_walk_weekly_known_count(void) {
    return sizeof WEEKLY_KNOWN / sizeof WEEKLY_KNOWN[0];
}

static bool posting_walk_weekly_matches(const posting_walk_weekly_known *entry, const walk_finding *finding) {
    return entry->rule == finding->rule && strstr(finding->words, entry->expected) != NULL;
}

static bool posting_walk_weekly_has_known(const char *story, const walk_finding *finding) {
    const size_t total = posting_walk_weekly_known_count();
    for (size_t index = 0; index < total; index++) {
        if (strcmp(WEEKLY_KNOWN[index].story, story) != 0) continue;
        if (posting_walk_weekly_matches(&WEEKLY_KNOWN[index], finding)) return true;
    }
    return false;
}

static bool posting_walk_weekly_has_finding(const posting_walk_weekly_known *entry, const walk_verdict *verdict) {
    for (uint32_t index = 0; index < verdict->count; index++) {
        if (posting_walk_weekly_matches(entry, &verdict->found[index])) return true;
    }
    return false;
}

void posting_walk_weekly_check_verdict(ctest_t *test, const char *story, const walk_verdict *verdict) {
    const size_t total = posting_walk_weekly_known_count();
    for (uint32_t index = 0; index < verdict->count; index++) {
        const bool matched = posting_walk_weekly_has_known(story, &verdict->found[index]);
        if (!matched) {
            (void)fprintf(stderr, "UNEXPECTED %s rule=%u words=%s\n", story,
                          (unsigned)verdict->found[index].rule, verdict->found[index].words);
        }
        posting_kit_true(test, matched, __LINE__);
    }
    for (size_t index = 0; index < total; index++) {
        if (strcmp(WEEKLY_KNOWN[index].story, story) != 0) continue;
        const bool seen = posting_walk_weekly_has_finding(&WEEKLY_KNOWN[index], verdict);
        if (!seen) {
            (void)fprintf(stderr, "CLEAN_KNOWN %s expected=%s\n", story, WEEKLY_KNOWN[index].expected);
        }
        posting_kit_true(test, seen, __LINE__);
    }
}

static bool posting_walk_weekly_same_entry(const posting_walk_weekly_known *first, const posting_walk_weekly_known *second) {
    if (first->rule != second->rule) return false;
    return strcmp(first->story, second->story) == 0 && strcmp(first->expected, second->expected) == 0;
}

static bool posting_walk_weekly_has_text(const char *words) {
    return words != NULL && words[0] != '\0';
}

static void posting_walk_weekly_check_known_entry(ctest_t *test, size_t index, size_t total) {
    const posting_walk_weekly_known *entry = &WEEKLY_KNOWN[index];
    posting_kit_true(test, posting_walk_weekly_has_text(entry->story), __LINE__);
    posting_kit_true(test, posting_walk_weekly_has_text(entry->expected), __LINE__);
    posting_kit_true(test, posting_walk_weekly_has_text(entry->why), __LINE__);
    posting_kit_true(test, entry->rule >= WALK_RULE_SHOWN && entry->rule <= WALK_RULE_WORKED_BY_HAND, __LINE__);
    for (size_t other = index + 1u; other < total; other++) {
        posting_kit_true(test, !posting_walk_weekly_same_entry(entry, &WEEKLY_KNOWN[other]), __LINE__);
    }
}

void posting_walk_weekly_check_known_table(ctest_t *test) {
    const size_t total = posting_walk_weekly_known_count();
    for (size_t index = 0; index < total; index++) {
        posting_walk_weekly_check_known_entry(test, index, total);
    }
}

void posting_walk_weekly_run_extra_known(ctest_t *test) {
    static const char *const EXTRAS[] = {"nleVaV", "nledaU", "nleVareaV"};
    for (size_t index = 0; index < sizeof EXTRAS / sizeof EXTRAS[0]; index++) {
        const walk_verdict *verdict = walk_judge_strict(test, EXTRAS[index]);
        posting_kit_u64(test, verdict->is_played, 1u, __LINE__);
        posting_walk_weekly_check_verdict(test, EXTRAS[index], verdict);
    }
}
