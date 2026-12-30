#ifndef LIB_DS_WAITRULE_WAITRULE_H
#define LIB_DS_WAITRULE_WAITRULE_H

#include <stdbool.h>
#include <stdint.h>

typedef struct waitrule_rule {
    uint32_t margin_s;
    uint32_t hold_most_s;
    uint32_t usual_warm_s;
    uint32_t rest_after_s;
    uint32_t stills_most;
} waitrule_rule;

typedef struct waitrule_wait {
    uint32_t warm_s;
    uint32_t held_s;
    uint32_t waited_s;
    uint32_t expected_s;
    uint32_t stills;
    bool can_go_on;
} waitrule_wait;

typedef enum { WAITRULE_HOLD = 1, WAITRULE_STILL, WAITRULE_REST } waitrule_verdict;

typedef struct waitrule_answer {
    waitrule_verdict verdict;
    uint32_t hold_s;
} waitrule_answer;

__attribute__((warn_unused_result)) waitrule_rule waitrule_usual(void);
__attribute__((warn_unused_result)) waitrule_answer waitrule_ask(const waitrule_rule *rule, const waitrule_wait *wait);

#endif
