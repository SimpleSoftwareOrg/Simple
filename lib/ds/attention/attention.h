#ifndef LIB_DS_ATTENTION_ATTENTION_H
#define LIB_DS_ATTENTION_ATTENTION_H

#include <stdbool.h>
#include <stdint.h>

enum { ATTENTION_DAYS = 7, ATTENTION_ROWS = 8, ATTENTION_QUIET_S = 300 };

typedef enum { ATTENTION_BEGIN = 1, ATTENTION_END, ATTENTION_ANSWER, ATTENTION_TIME } attention_kind;

typedef enum { ATTENTION_TOO_FEW_DAYS = 0, ATTENTION_FITS, ATTENTION_ABOVE_TARGET, ATTENTION_ABOVE_LIMIT } attention_load;

typedef struct attention_rule {
    uint32_t target_s;
    uint32_t limit_s;
    uint32_t decisions_most;
    uint32_t busy_days;
    uint32_t days_least;
} attention_rule;

typedef struct attention_sign {
    uint64_t at_s;
    uint64_t day_ends_s;
    uint64_t entry;
    uint32_t day;
    attention_kind kind;
} attention_sign;

typedef struct attention_spent {
    uint32_t seconds;
    uint32_t decisions;
} attention_spent;

typedef struct attention {
    attention_spent rows[ATTENTION_ROWS];
    uint64_t at_s;
    uint64_t sign_s;
    uint64_t counted_s;
    uint64_t day_ends_s;
    uint64_t entry;
    uint32_t day;
    uint32_t first_day;
    bool begun;
    bool open;
} attention;

typedef struct attention_report {
    uint64_t seconds;
    uint64_t mean_s;
    uint64_t decisions;
    uint32_t days;
    uint32_t busy_days;
    attention_load load;
    bool is_queue;
} attention_report;

__attribute__((warn_unused_result)) attention_rule attention_usual(void);
__attribute__((warn_unused_result)) bool attention_add(attention *person, const attention_sign *sign);
__attribute__((warn_unused_result)) attention_spent attention_on(const attention *person, uint32_t day);
__attribute__((warn_unused_result)) attention_report attention_week(const attention_rule *rule, const attention *person);

#endif
