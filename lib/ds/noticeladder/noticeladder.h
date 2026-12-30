#ifndef LIB_DS_NOTICELADDER_NOTICELADDER_H
#define LIB_DS_NOTICELADDER_NOTICELADDER_H

#include <stdbool.h>
#include <stdint.h>

enum { NOTICELADDER_STAGES = 3, NOTICELADDER_MINUTE_S = 60, NOTICELADDER_AGENT_MINUTES = 10, NOTICELADDER_LEAD_MINUTES = 30 };

typedef enum {
    NOTICELADDER_NOBODY = 0,
    NOTICELADDER_AGENT,
    NOTICELADDER_LEAD,
    NOTICELADDER_OWNERS,
    NOTICELADDER_PERSON
} noticeladder_step;

typedef enum { NOTICELADDER_TO_AGENT = 1, NOTICELADDER_TO_LEAD = 2, NOTICELADDER_TO_OWNERS = 4, NOTICELADDER_TO_PERSON = 8 } noticeladder_whom;

typedef struct noticeladder_row {
    noticeladder_step steps[NOTICELADDER_STAGES];
    uint32_t minutes[NOTICELADDER_STAGES];
} noticeladder_row;

typedef struct noticeladder_entry {
    uint64_t since_s;
    noticeladder_step step;
    uint32_t reachable;
    bool held;
    bool users_hurt;
} noticeladder_entry;

typedef enum { NOTICELADDER_REFUSED = 0, NOTICELADDER_STAY, NOTICELADDER_GO, NOTICELADDER_END } noticeladder_move;

typedef struct noticeladder_answer {
    uint64_t until_s;
    noticeladder_move move;
    noticeladder_step step;
    uint32_t tell;
} noticeladder_answer;

__attribute__((warn_unused_result)) bool noticeladder_row_ok(const noticeladder_row *row);
__attribute__((warn_unused_result)) noticeladder_answer noticeladder_next(const noticeladder_row *row, const noticeladder_entry *entry, uint64_t now_s);

#endif
