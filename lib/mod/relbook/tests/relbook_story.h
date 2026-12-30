#ifndef LIB_MOD_RELBOOK_TESTS_RELBOOK_STORY_H
#define LIB_MOD_RELBOOK_TESTS_RELBOOK_STORY_H

#include "lib/mod/relbook/tests/relbook_bench.h"

enum {
    RELBOOK_STORY_ASKER = 4711,
    RELBOOK_STORY_BEN = 7,
    RELBOOK_STORY_ANN = 8,
    RELBOOK_STORY_PROJECT = 1,
    RELBOOK_STORY_COMMIT = 12,
    RELBOOK_STORY_HOUR = 3600,
    RELBOOK_STORY_DAY = 86400
};

typedef struct relbook_story {
    const char *system;
    const char *plan;
    const char *declaration;
    uint64_t release;
    uint64_t approval;
    uint32_t project;
    uint8_t before;
    uint8_t after;
    uint8_t replay;
    uint8_t way;
    uint8_t approval_what;
    bool nobody;
} relbook_story;

extern const char relbook_story_usual[];
extern const char relbook_story_empty[];
extern const char relbook_story_copy[];

void relbook_story_in(uint32_t project);
__attribute__((warn_unused_result)) const relbook_pair *relbook_story_pair(uint32_t project, const char *system);
__attribute__((warn_unused_result)) uint8_t relbook_story_served(uint32_t project, const char *system);
__attribute__((warn_unused_result)) relbook_story relbook_story_of(uint64_t release, const char *plan);
__attribute__((warn_unused_result)) bool relbook_story_order(const relbook_story *story);
void relbook_story_fold_into(relbook_book *book, const relbook_story *story);
__attribute__((warn_unused_result)) bool relbook_story_fold_order(const relbook_story *story);
__attribute__((warn_unused_result)) bool relbook_story_begin(uint64_t release, const char *plan);
__attribute__((warn_unused_result)) bool relbook_story_live_for_one(uint64_t release, const char *plan);
__attribute__((warn_unused_result)) bool relbook_story_at_a_tenth(uint64_t release, const char *plan);

__attribute__((warn_unused_result)) const relbook_row *relbook_story_row(uint64_t release);
__attribute__((warn_unused_result)) uint32_t relbook_story_stage(uint64_t release);
__attribute__((warn_unused_result)) uint32_t relbook_story_result(uint64_t release);
__attribute__((warn_unused_result)) uint32_t relbook_story_reason(uint64_t release);
__attribute__((warn_unused_result)) bool relbook_story_said(uint64_t release, uint8_t result, uint8_t reason);

__attribute__((warn_unused_result)) release_figures relbook_story_figures(uint64_t release, uint64_t compared, uint8_t judged);
__attribute__((warn_unused_result)) bool relbook_story_send(const release_figures *event);
__attribute__((warn_unused_result)) bool relbook_story_ready(uint64_t release);
__attribute__((warn_unused_result)) bool relbook_story_answer(uint64_t release, uint64_t compared, uint8_t judged);
__attribute__((warn_unused_result)) bool relbook_story_found(uint64_t release, uint64_t customer);
__attribute__((warn_unused_result)) bool relbook_story_copy_until(uint64_t release, int64_t until_us);
__attribute__((warn_unused_result)) bool relbook_story_yes(uint64_t release, uint16_t step, uint64_t number, uint8_t what);
__attribute__((warn_unused_result)) bool relbook_story_stop(uint64_t release, uint8_t why);
__attribute__((warn_unused_result)) bool relbook_story_guard(uint64_t release);
__attribute__((warn_unused_result)) bool relbook_story_freeze(uint8_t is_on, uint8_t reason, uint32_t person);
__attribute__((warn_unused_result)) bool relbook_story_hold(uint32_t project, uint8_t is_on, uint8_t reason);
__attribute__((warn_unused_result)) bool relbook_story_runs(uint32_t project, const char *system, uint8_t digest, uint8_t before);
__attribute__((warn_unused_result)) bool relbook_story_went_back(uint32_t project, uint8_t digest, uint8_t before);
__attribute__((warn_unused_result)) bool relbook_story_tick(uint32_t seconds);
__attribute__((warn_unused_result)) bool relbook_story_has(const char *system, uint64_t customer, uint64_t country);
__attribute__((warn_unused_result)) uint32_t relbook_story_others(const char *system);

#endif
