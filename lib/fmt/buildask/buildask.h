#ifndef LIB_FMT_BUILDASK_BUILDASK_H
#define LIB_FMT_BUILDASK_BUILDASK_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"

enum { BUILDASK_DIGEST_BYTES = 32, BUILDASK_REDS = 16, BUILDASK_TOUCHED = 16, BUILDASK_CHECKS = 64, BUILDASK_ENDED = 64, BUILDASK_PARTS = 3 };

enum { BUILDASK_AVOIDABLE = 31, BUILDASK_MACHINES = 255 };

enum { BUILDASK_PROJECT_BYTES = 64, BUILDASK_NAME_BYTES = 512, BUILDASK_TEXT_BYTES = 400, BUILDASK_GAPS_BYTES = 1024 };

typedef enum buildask_kind { BUILDASK_FOLDER = 1, BUILDASK_PARENTS, BUILDASK_WHOLE, BUILDASK_REQUIRED } buildask_kind;
typedef enum buildask_use { BUILDASK_LOOK = 1, BUILDASK_LAND } buildask_use;
typedef enum buildask_store { BUILDASK_STORE_ANY = 1, BUILDASK_STORE_NONE } buildask_store;
typedef enum buildask_mode { BUILDASK_RELEASE = 1, BUILDASK_SANITIZER = 2, BUILDASK_FUZZ = 4 } buildask_mode;
typedef enum buildask_verdict { BUILDASK_GREEN = 1, BUILDASK_RED, BUILDASK_NOT_PROVEN, BUILDASK_MACHINE_FAULT } buildask_verdict;
typedef enum buildask_level { BUILDASK_REHEARSAL = 1, BUILDASK_SHARED_MACHINE, BUILDASK_CLEAN_MACHINE } buildask_level;
typedef enum buildask_class { BUILDASK_QUICK = 1, BUILDASK_JUDGE } buildask_class;
typedef enum buildask_said { BUILDASK_CHECK_RED = 1, BUILDASK_CHECK_GREEN, BUILDASK_CHECK_NOTHING, BUILDASK_CHECK_DID_NOT_RUN } buildask_said;
typedef enum buildask_why { BUILDASK_ALWAYS = 1, BUILDASK_TRIAL, BUILDASK_DRAWN } buildask_why;

typedef enum buildask_reason {
    BUILDASK_NO_REASON = 0,
    BUILDASK_OTHER_IMAGE,
    BUILDASK_OTHER_ENGINE,
    BUILDASK_FEWER_TARGETS,
    BUILDASK_OTHER_QUESTION,
    BUILDASK_OTHER_CLASS,
    BUILDASK_QUICK_FOR_LANDING,
    BUILDASK_FOLDER_FOR_LANDING,
    BUILDASK_NOTHING_TOUCHED,
    BUILDASK_NOTHING_REQUIRED,
    BUILDASK_NOT_COVERED,
    BUILDASK_CHECK_MISSING,
    BUILDASK_NOT_CLAIMED,
    BUILDASK_NOT_FRESH,
    BUILDASK_REASONS
} buildask_reason;

typedef struct buildask_digest {
    uint8_t bytes[BUILDASK_DIGEST_BYTES];
} buildask_digest;

typedef struct buildask_question {
    core_str_t project;
    core_str_t targets;
    buildask_digest tree;
    buildask_digest against;
    buildask_digest required;
    buildask_digest engine;
    buildask_digest image;
    buildask_digest policy;
    uint64_t part;
    uint64_t parts;
    uint64_t wall_limit_ms;
    uint64_t memory_limit_bytes;
    uint32_t kind;
    uint32_t use;
    uint32_t modes;
    uint32_t store;
    buildask_digest asker;
    buildask_digest key;
} buildask_question;

typedef struct buildask_ended {
    uint64_t workspace;
    uint64_t edit;
} buildask_ended;

typedef struct buildask_order {
    buildask_question question;
    uint64_t workspace;
    uint64_t edit;
    buildask_digest table;
    uint64_t avoid;
    uint64_t ended_count;
    buildask_ended ended[BUILDASK_ENDED];
    buildask_digest digest;
} buildask_order;

typedef struct buildask_red {
    core_str_t name;
    core_str_t text;
    uint64_t machine;
} buildask_red;

typedef struct buildask_check_row {
    core_str_t name;
    buildask_digest version;
    uint64_t milliseconds;
    uint64_t drawn;
    uint32_t said;
    uint32_t why;
} buildask_check_row;

typedef struct buildask_answer {
    buildask_digest key;
    buildask_digest asker;
    buildask_digest engine;
    buildask_digest log;
    uint32_t verdict;
    uint32_t level;
    uint32_t engine_class;
    uint64_t machine;
    uint64_t required;
    uint64_t covered;
    uint64_t red;
    uint64_t ran;
    uint64_t stored;
    uint64_t waited_ms;
    uint64_t first_red_ms;
    uint64_t ended_ms;
    uint64_t peak_bytes;
    uint64_t touched;
    uint64_t check_count;
    core_str_t not_covered;
    buildask_red reds[BUILDASK_REDS];
    core_str_t touched_names[BUILDASK_TOUCHED];
    buildask_check_row checks[BUILDASK_CHECKS];
} buildask_answer;

typedef struct buildask_engine {
    buildask_digest engine;
    uint32_t engine_class;
} buildask_engine;

typedef struct buildask_rules {
    buildask_digest image;
    const buildask_engine *engines;
    size_t engine_count;
    core_str_t required;
} buildask_rules;

typedef struct buildask_list {
    buildask_digest digest;
    uint64_t pairs;
    bool names_held;
} buildask_list;

typedef struct buildask_judged {
    buildask_verdict verdict;
    buildask_reason reason;
} buildask_judged;

__attribute__((warn_unused_result)) bool buildask_question_write(core_buf_t *into, buildask_question *question);
__attribute__((warn_unused_result)) bool buildask_question_read(core_str_t text, buildask_question *question);
__attribute__((warn_unused_result)) bool buildask_order_write(core_buf_t *into, buildask_order *order);
__attribute__((warn_unused_result)) bool buildask_order_read(core_str_t text, buildask_order *order);
__attribute__((warn_unused_result)) bool buildask_answer_write(core_buf_t *into, const buildask_answer *answer);
__attribute__((warn_unused_result)) bool buildask_answer_read(core_str_t text, buildask_answer *answer);

__attribute__((warn_unused_result)) buildask_reason buildask_check(const buildask_question *question, const buildask_rules *rules);
__attribute__((warn_unused_result)) buildask_judged buildask_judge(const buildask_answer *answer, const buildask_question *question,
                                                                   const buildask_rules *rules);
__attribute__((warn_unused_result)) buildask_judged buildask_judge_by_digest(const buildask_answer *answer, const buildask_question *question,
                                                                             const buildask_rules *rules, const buildask_list *list);
__attribute__((warn_unused_result)) const char *buildask_reason_text(buildask_reason reason);

#endif
