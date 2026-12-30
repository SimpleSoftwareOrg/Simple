#ifndef LIB_DS_LANDDOOR_LANDDOOR_H
#define LIB_DS_LANDDOOR_LANDDOOR_H

#include <stdbool.h>
#include <stdint.h>

enum { LANDDOOR_QUESTION_BYTES = 32, LANDDOOR_ANSWERS = 128, LANDDOOR_ROWS = 8 };

typedef enum {
    LANDDOOR_NO_REASON = 0,
    LANDDOOR_OTHER_WRITER,
    LANDDOOR_OLD_NUMBER,
    LANDDOOR_ONE_COPY,
    LANDDOOR_WRONG_TREE,
    LANDDOOR_ANSWER_WITHDRAWN,
    LANDDOOR_STOPPED,
    LANDDOOR_GOOD_BEHIND
} landdoor_reason;

typedef enum {
    LANDDOOR_NO_FACT = 0,
    LANDDOOR_STARTED,
    LANDDOOR_BEGAN,
    LANDDOOR_GONE,
    LANDDOOR_PERSON_OPENED
} landdoor_kind;

typedef struct landdoor_fact {
    landdoor_kind kind;
    landdoor_reason reason;
    uint32_t time_s;
    uint8_t question[LANDDOOR_QUESTION_BYTES];
    bool fresh;
    bool green;
} landdoor_fact;

typedef enum { LANDDOOR_NOT_TOLD = 0, LANDDOOR_HOLDS, LANDDOOR_OVER } landdoor_word;

typedef struct landdoor_row {
    landdoor_word word;
    uint32_t since_s;
} landdoor_row;

typedef struct landdoor_withdrawn {
    uint8_t question[LANDDOOR_QUESTION_BYTES];
    uint32_t since_s;
} landdoor_withdrawn;

typedef struct landdoor {
    landdoor_row rows[LANDDOOR_ROWS];
    uint32_t count;
    uint32_t unnamed;
    landdoor_withdrawn answers[LANDDOOR_ANSWERS];
} landdoor;

typedef enum {
    LANDDOOR_APPLIED = 0,
    LANDDOOR_UNKNOWN_FACT,
    LANDDOOR_UNKNOWN_REASON,
    LANDDOOR_ALREADY_SO,
    LANDDOOR_DOES_NOT_HOLD,
    LANDDOOR_ONLY_A_PERSON,
    LANDDOOR_NOT_FOR_A_PERSON,
    LANDDOOR_NO_SUCH_ANSWER,
    LANDDOOR_NOT_FRESH,
    LANDDOOR_NOT_GREEN
} landdoor_rc;

typedef enum { LANDDOOR_SHUT = 0, LANDDOOR_ONLY_REPAIRS, LANDDOOR_OPEN } landdoor_way;

typedef struct landdoor_held {
    landdoor_reason reason;
    landdoor_word word;
    uint32_t since_s;
} landdoor_held;

typedef struct landdoor_view {
    landdoor_way way;
    uint32_t count;
    landdoor_held held[LANDDOOR_ROWS];
} landdoor_view;

__attribute__((warn_unused_result)) landdoor_rc landdoor_apply(landdoor *door, const landdoor_fact *fact);
void landdoor_look(const landdoor *door, landdoor_view *view);

#endif
