#ifndef LIB_DS_RELGUARD_RELGUARD_H
#define LIB_DS_RELGUARD_RELGUARD_H

#include <stdbool.h>
#include <stdint.h>

enum { RELGUARD_TIMES = 1000, RELGUARD_FIGURES = 16, RELGUARD_NAMED = 4, RELGUARD_NAME = 32 };

typedef enum { RELGUARD_OLD = 0, RELGUARD_NEW, RELGUARD_SIDES } relguard_side;

typedef enum { RELGUARD_GO_ON = 0, RELGUARD_HOLD, RELGUARD_STOP, RELGUARD_WORDS } relguard_word;

typedef enum {
    RELGUARD_NO_REASON = 0,
    RELGUARD_DIFFERENT,
    RELGUARD_MISSING,
    RELGUARD_DIED,
    RELGUARD_LATE,
    RELGUARD_SLOW,
    RELGUARD_WORSE,
    RELGUARD_SILENT,
    RELGUARD_ASKED
} relguard_reason;

typedef struct relguard_rule {
    uint64_t late_least_ns;
    uint64_t hold_after_ns;
    uint64_t stop_after_ns;
    uint32_t different_from;
    uint32_t missing_from;
    uint32_t late_factor;
    uint32_t late_last;
    uint32_t slow_factor;
    uint32_t slow_least;
    uint32_t slow_last;
    uint32_t worse_factor;
    uint32_t worse_cases;
    uint32_t worse_total;
    uint32_t worse_apart;
    uint32_t judged_factor;
    uint32_t judged_cases;
    uint32_t judged_total;
    uint32_t judged_apart;
} relguard_rule;

typedef struct relguard_answer {
    relguard_word word;
    relguard_reason reason;
    uint64_t value;
    uint64_t limit;
    char name[RELGUARD_NAME];
} relguard_answer;

typedef enum { RELGUARD_SAME = 0, RELGUARD_CHANGED, RELGUARD_UNCHANGED, RELGUARD_OUTSIDE } relguard_verdict;

typedef struct relguard_row {
    char name[RELGUARD_NAME];
    relguard_side side;
    uint32_t cases;
    uint32_t total;
} relguard_row;

typedef struct relguard_limit {
    char name[RELGUARD_NAME];
    uint32_t factor;
    uint32_t least_total;
} relguard_limit;

typedef struct relguard_sum {
    uint32_t cases;
    uint32_t total;
} relguard_sum;

typedef enum { RELGUARD_TOO_FEW = 0, RELGUARD_NOT_WORSE, RELGUARD_GOT_WORSE, RELGUARD_FACTS } relguard_fact;

typedef struct relguard_judgement {
    relguard_fact fact;
    char name[RELGUARD_NAME];
    relguard_sum before;
    relguard_sum now;
    uint32_t counted;
    uint32_t needed;
} relguard_judgement;

typedef struct relguard_times {
    uint64_t ring[RELGUARD_TIMES];
    uint64_t sorted[RELGUARD_TIMES];
    uint32_t count;
    uint32_t next;
} relguard_times;

typedef struct relguard_figure {
    char name[RELGUARD_NAME];
    relguard_sum sums[RELGUARD_SIDES];
    uint32_t factor;
    uint32_t least_total;
    bool named;
} relguard_figure;

typedef struct relguard {
    relguard_rule rule;
    relguard_answer answer;
    relguard_times steps[RELGUARD_SIDES];
    uint64_t slower_for[RELGUARD_SIDES];
    relguard_times waits;
    relguard_figure figures[RELGUARD_FIGURES];
    uint64_t heard_ns;
    uint64_t different;
    uint64_t unchanged;
    uint32_t figure_count;
    bool changed;
    bool refused;
} relguard;

__attribute__((warn_unused_result)) relguard_rule relguard_usual(void);
void relguard_begin(relguard *guard, const relguard_rule *rule, uint64_t now_ns);
__attribute__((warn_unused_result)) bool relguard_step(relguard *guard, const relguard_limit *limits, uint32_t count);

__attribute__((warn_unused_result)) relguard_answer relguard_look(relguard *guard, uint64_t now_ns);
__attribute__((warn_unused_result)) relguard_answer relguard_alive(relguard *guard, uint64_t now_ns);
__attribute__((warn_unused_result)) relguard_answer relguard_compared(relguard *guard, relguard_verdict verdict, uint64_t now_ns);
__attribute__((warn_unused_result)) relguard_answer relguard_waited(relguard *guard, relguard_side side, uint64_t wait_ns, uint64_t now_ns);
__attribute__((warn_unused_result)) relguard_answer relguard_took(relguard *guard, relguard_side side, uint64_t step_ns, uint64_t now_ns);
__attribute__((warn_unused_result)) relguard_answer relguard_count(relguard *guard, const relguard_row *row, uint64_t now_ns);
__attribute__((warn_unused_result)) relguard_answer relguard_died(relguard *guard);
__attribute__((warn_unused_result)) relguard_answer relguard_asked(relguard *guard);

__attribute__((warn_unused_result)) uint64_t relguard_patience_ns(const relguard *guard);
__attribute__((warn_unused_result)) bool relguard_counted(const relguard *guard, const char *name);
__attribute__((warn_unused_result)) relguard_judgement relguard_judged(const relguard *guard);

#endif
