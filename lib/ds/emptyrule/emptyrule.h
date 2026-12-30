#ifndef LIB_DS_EMPTYRULE_EMPTYRULE_H
#define LIB_DS_EMPTYRULE_EMPTYRULE_H

#include <stdbool.h>
#include <stdint.h>

enum { EMPTYRULE_WHOLE_PPM = 1000000 };

typedef enum { EMPTYRULE_CANNOT_TELL = 0, EMPTYRULE_ENOUGH, EMPTYRULE_MAY_BE_EMPTY, EMPTYRULE_WILL_BE_EMPTY } emptyrule_verdict;

typedef struct emptyrule_time {
    bool known;
    int64_t at_ms;
} emptyrule_time;

typedef struct emptyrule_need {
    bool known;
    uint64_t share_ppm;
} emptyrule_need;

typedef struct emptyrule_limit {
    emptyrule_time early_end;
    emptyrule_time late_end;
    emptyrule_time reset;
    bool used_known;
    uint32_t used_ppm;
    bool stale;
    bool empty;
} emptyrule_limit;

typedef struct emptyrule_question {
    emptyrule_limit limit;
    const emptyrule_need *needs;
    uint32_t count;
    int64_t now_ms;
} emptyrule_question;

typedef struct emptyrule_answer {
    emptyrule_verdict verdict;
    uint32_t guessed;
    uint64_t needed_ppm;
    uint64_t fits_ppm;
    emptyrule_time early_end;
    emptyrule_time late_end;
    emptyrule_time reset;
} emptyrule_answer;

typedef struct emptyrule_state {
    emptyrule_answer shown;
    emptyrule_verdict before;
} emptyrule_state;

__attribute__((warn_unused_result)) emptyrule_answer emptyrule_judge(const emptyrule_question *question);
__attribute__((warn_unused_result)) emptyrule_answer emptyrule_look(emptyrule_state *state, const emptyrule_question *question);

#endif
