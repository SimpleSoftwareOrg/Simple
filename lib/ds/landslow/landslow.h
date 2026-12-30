#ifndef LIB_DS_LANDSLOW_LANDSLOW_H
#define LIB_DS_LANDSLOW_LANDSLOW_H

#include <stdbool.h>
#include <stdint.h>

enum { LANDSLOW_TIMES = 32, LANDSLOW_FEWEST_TIMES = 5, LANDSLOW_FACTOR = 3, LANDSLOW_LEAST_S = 600, LANDSLOW_MOST_S = 3600 };
enum { LANDSLOW_STEPS = 17, LANDSLOW_LATES = 2 };

typedef struct landslow_times {
    uint32_t seconds[LANDSLOW_TIMES];
    uint32_t count;
    uint32_t next;
} landslow_times;

_Static_assert(sizeof(landslow_times) == 136, "a row of times is 136 bytes");

typedef struct landslow_seen {
    uint32_t late;
    uint32_t took_s;
    bool in_time;
} landslow_seen;

typedef struct landslow_question {
    landslow_seen steps[LANDSLOW_STEPS];
    uint32_t count;
    landslow_seen alone;
    uint32_t alone_step;
} landslow_question;

typedef enum {
    LANDSLOW_NO_QUESTION = 0,
    LANDSLOW_ASK_ELSEWHERE,
    LANDSLOW_ASK_STEP,
    LANDSLOW_ASK_ALONE,
    LANDSLOW_IN_TIME,
    LANDSLOW_LATEST_SLOW,
    LANDSLOW_SET_ASIDE,
    LANDSLOW_TOGETHER
} landslow_kind;

typedef struct landslow_answer {
    landslow_kind kind;
    uint32_t step;
    uint32_t with_s;
    uint32_t before_s;
    uint32_t alone_s;
} landslow_answer;

void landslow_add(landslow_times *times, uint32_t took_s);
__attribute__((warn_unused_result)) uint32_t landslow_limit(const landslow_times *times);
__attribute__((warn_unused_result)) landslow_answer landslow_next(const landslow_question *question);

#endif
