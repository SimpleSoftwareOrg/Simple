#ifndef LIB_DS_JUDGECHANGE_JUDGECHANGE_H
#define LIB_DS_JUDGECHANGE_JUDGECHANGE_H

#include <stdint.h>

enum { JUDGECHANGE_DIGEST_BYTES = 32, JUDGECHANGE_VERDICTS = 64 };

typedef struct judgechange_digest {
    uint8_t bytes[JUDGECHANGE_DIGEST_BYTES];
} judgechange_digest;

typedef struct judgechange_judge {
    judgechange_digest gate;
    judgechange_digest toolchain;
    judgechange_digest policy;
    judgechange_digest image;
} judgechange_judge;

typedef enum {
    JUDGECHANGE_GATE = 1,
    JUDGECHANGE_TOOLCHAIN = 2,
    JUDGECHANGE_POLICY = 4,
    JUDGECHANGE_IMAGE = 8
} judgechange_part;

typedef enum { JUDGECHANGE_NO_WORD = 0, JUDGECHANGE_GREEN, JUDGECHANGE_RED, JUDGECHANGE_MACHINE_FAILED } judgechange_said;

typedef struct judgechange_verdict {
    judgechange_digest tree;
    judgechange_judge judge;
    judgechange_said said;
    uint32_t required;
    uint32_t seen;
} judgechange_verdict;

typedef struct judgechange_question {
    judgechange_judge before;
    judgechange_judge after;
    judgechange_digest changed_tree;
    judgechange_digest merged_tree;
    const judgechange_verdict *verdicts;
    uint32_t verdict_count;
    uint32_t other_files;
} judgechange_question;

typedef enum { JUDGECHANGE_NO_QUESTION = 0, JUDGECHANGE_NO_CHANGE, JUDGECHANGE_LANDS, JUDGECHANGE_MISSING } judgechange_state;

typedef enum {
    JUDGECHANGE_OTHER_FILES = 1,
    JUDGECHANGE_ASK_OLD = 2,
    JUDGECHANGE_OLD_IS_RED = 4,
    JUDGECHANGE_ASK_NEW = 8,
    JUDGECHANGE_NEW_IS_RED = 16
} judgechange_lack;

typedef struct judgechange_answer {
    judgechange_state state;
    uint32_t changed;
    uint32_t missing;
} judgechange_answer;

__attribute__((warn_unused_result)) uint32_t judgechange_changed(const judgechange_judge *before, const judgechange_judge *after);
__attribute__((warn_unused_result)) judgechange_answer judgechange_look(const judgechange_question *question);

#endif
