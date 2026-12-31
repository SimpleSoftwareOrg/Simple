#ifndef SYSTEMS_POSTING_SYSTEM_TESTS_POSTING_ADVICE_KIT_H
#define SYSTEMS_POSTING_SYSTEM_TESTS_POSTING_ADVICE_KIT_H

#include "systems/posting/system/walks/tests/posting_walk_rules.h"

enum {
    ADVICE_MAX_STEPS = 10,
    ADVICE_MAX_WAYS = 10,
    ADVICE_MAX_SENTENCE = 640,
    ADVICE_MAX_WAY = 384,
    ADVICE_MAX_HISTORY = 64,
    ADVICE_MAX_NOTE = 256,
    ADVICE_COMPOSE_TOOL = 22,
    ADVICE_EDITOR_PERSON = 21,
    ADVICE_WAIT_SECONDS = 300
};

typedef enum advice_step_kind {
    ADVICE_STEP_NONE = 0,
    ADVICE_STEP_SHOW = 1,
    ADVICE_STEP_EDIT = 2,
    ADVICE_STEP_APPROVE = 3,
    ADVICE_STEP_REJECT = 4,
    ADVICE_STEP_WITHDRAW = 5,
    ADVICE_STEP_SCHEDULE = 6,
    ADVICE_STEP_RESOLVE = 7,
    ADVICE_STEP_ROUTE_IDS = 8,
    ADVICE_STEP_COMPOSE = 9,
    ADVICE_STEP_WAIT = 10,
    ADVICE_STEP_HAND_DELETE = 11,
    ADVICE_STEP_HAND_CORRECT = 12,
    ADVICE_STEP_HAND_POST = 13,
    ADVICE_STEP_WAITING = 14,
    ADVICE_STEP_ALERTS = 15,
    ADVICE_STEP_WHERE = 16,
    ADVICE_STEP_WAITING_ALL = 17,
    ADVICE_STEP_MANUAL_POSTED = 18,
    ADVICE_STEP_MANUAL_SKIP = 19,
    ADVICE_STEP_PUBLISH = 20
} advice_step_kind;

typedef enum advice_finding_kind {
    ADVICE_FIND_NONE = 0,
    ADVICE_FIND_UNKNOWN_LEAD = 1,
    ADVICE_FIND_UNHANDLED = 2,
    ADVICE_FIND_REFUSED = 3,
    ADVICE_FIND_BAD_END = 4,
    ADVICE_FIND_SAME_ADVICE = 5,
    ADVICE_FIND_EDITOR_DENIED = 6,
    ADVICE_FIND_QUIET_CLAIM = 7,
    ADVICE_FIND_ONLINE_CLAIM = 8
} advice_finding_kind;

typedef enum advice_setup_kind {
    ADVICE_SETUP_PLAIN = 0,
    ADVICE_SETUP_NAME_TERM = 1,
    ADVICE_SETUP_NAME_PRICE = 2,
    ADVICE_SETUP_TEXT_PRICE = 3
} advice_setup_kind;

typedef struct advice_step {
    uint8_t kind;
    uint8_t outcome;
    uint8_t reserved[6];
    char pub_id[WALK_HEX];
} advice_step;

typedef struct advice_way {
    advice_step steps[ADVICE_MAX_STEPS];
    uint32_t count;
    uint8_t unplayable;
    uint8_t schedule_not_needed;
    uint8_t reserved[2];
    char text[ADVICE_MAX_WAY];
} advice_way;

typedef struct advice_source {
    uint16_t tool;
    uint8_t is_refusal;
    uint8_t is_after_accept;
    uint8_t reserved[4];
    const char *label;
} advice_source;

typedef struct advice_stats {
    uint32_t histories;
    uint32_t ways;
    uint32_t calls;
    uint32_t unplayable;
    uint32_t findings;
    uint32_t unexpected;
    uint32_t other_post;
} advice_stats;

typedef struct advice_context {
    char history[ADVICE_MAX_HISTORY];
    uint32_t delay_s;
    uint8_t setup;
    uint8_t step;
    uint8_t reason;
    uint8_t reserved;
    uint16_t tool;
    uint16_t compose_seq;
} advice_context;

typedef void (*advice_report_fn)(ctest_t *test, const advice_context *context,
                                 uint8_t kind, const char *detail);
typedef void (*advice_audit_report_fn)(uint32_t observed, uint32_t expected, bool is_count);

typedef struct advice_report_ops {
    advice_report_fn report;
} advice_report_ops;

typedef struct advice_audit_ops {
    advice_audit_report_fn report;
} advice_audit_ops;

void advice_stats_reset(void);
__attribute__((warn_unused_result)) const advice_stats *advice_stats_get(void);
void advice_set_reporter(const advice_report_ops *reporter);
void advice_set_audit_reporter(const advice_audit_ops *reporter);

__attribute__((warn_unused_result)) bool advice_leads_match(const char *sentence);
__attribute__((warn_unused_result)) const char *advice_unplay_reason(const char *way_text);
__attribute__((warn_unused_result)) const char *advice_step_name(uint8_t kind);
__attribute__((warn_unused_result)) bool advice_needs_lead_check(const char *sentence);
__attribute__((warn_unused_result)) bool advice_split_ways(const char *sentence, advice_way *ways, size_t *out_count);
__attribute__((warn_unused_result)) bool advice_parse_way(const char *way_text, const char *row_text, advice_way *out_way);
__attribute__((warn_unused_result)) bool advice_replay(ctest_t *test, const advice_context *context);
__attribute__((warn_unused_result)) bool advice_run_step(ctest_t *test, advice_context *context, const advice_step *step);
void advice_probe_step(ctest_t *test, advice_context *context, const advice_step *step);
__attribute__((warn_unused_result)) uint8_t advice_last_reason(void);
void advice_remember_finding(const advice_context *context, uint8_t finding);
void advice_case_done(ctest_t *test, uint8_t program, const char *case_name);
void advice_case_mark(void);
void advice_check_end(ctest_t *test, const advice_context *context, const advice_way *way);

enum {
    ADVICE_PROGRAM_EVERY = 0,
    ADVICE_PROGRAM_PAIRS = 1,
    ADVICE_PROGRAM_FULL_PAIRS = 2,
    ADVICE_PROGRAM_TRIPLES = 3,
    ADVICE_PROGRAM_FOLLOWED = 4,
    ADVICE_PROGRAM_STORIES = 5,
    ADVICE_PROGRAM_WEEKLY = 6,
    ADVICE_PROGRAM_COUNT = 7
};
void advice_emit_finding(ctest_t *test, const advice_context *context, uint8_t kind, const char *detail);
void advice_bump_ways(void);
void advice_bump_calls(void);
void advice_bump_unplayable(void);
void advice_bump_histories(void);
void advice_bump_other_post(void);
__attribute__((warn_unused_result)) bool advice_row_is_other_post(const char *row);
__attribute__((warn_unused_result)) bool advice_quiet_claim_right(const char *row);
void advice_check_claims(ctest_t *test, advice_context *context, const char *line);
__attribute__((warn_unused_result)) bool advice_line_should_skip(const char *line);
void advice_audit_fail(ctest_t *test, uint32_t observed, uint32_t expected, bool is_count);
__attribute__((warn_unused_result)) uint32_t advice_other_expected(uint8_t program, const char *case_name);
__attribute__((warn_unused_result)) uint32_t advice_other_program_total(uint8_t program);
void advice_other_check(ctest_t *test, uint8_t program, const char *case_name, uint32_t observed);
void advice_check_reply(ctest_t *test, advice_context *context, const char *reply);
void advice_check_history(ctest_t *test, const char *history, uint32_t delay_s, uint8_t setup);
void advice_check_core_history(ctest_t *test, const char *history, uint32_t delay_s);
void advice_check_pair_slice(ctest_t *test, const char *start, const char *firsts, const char *seconds);
void advice_check_stories(ctest_t *test, const char *const *stories, size_t count);
void advice_check_followed_history(ctest_t *test, const char *history, uint32_t delay_s);
void advice_check_followed_slice(ctest_t *test, const char *start, const char *firsts, const char *seconds);
void advice_run_followed_pairs(ctest_t *test, const char *start, const char *firsts);
void advice_check_followed_stories(ctest_t *test, const char *const *stories, size_t count);
void advice_run_followed_way(ctest_t *test, advice_context *context, const advice_way *way);

#endif
