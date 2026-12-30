#ifndef LIB_DS_HARMRULE_HARMRULE_H
#define LIB_DS_HARMRULE_HARMRULE_H

#include <stdbool.h>
#include <stdint.h>

typedef enum { HARMRULE_UNKNOWN = 0, HARMRULE_FINE, HARMRULE_HOT, HARMRULE_WEARS_OUT, HARMRULE_FAILING } harmrule_verdict;

typedef enum {
    HARMRULE_NO_CAUSE = 0,
    HARMRULE_PROCESSOR_HEAT,
    HARMRULE_DISK_HEAT,
    HARMRULE_USED_LIFE,
    HARMRULE_SPARE,
    HARMRULE_ERRORS
} harmrule_cause;

typedef enum { HARMRULE_NO_SIDE = 0, HARMRULE_COOL_SIDE, HARMRULE_BETWEEN, HARMRULE_HOT_SIDE } harmrule_side;

typedef struct harmrule_answer {
    harmrule_verdict verdict;
    harmrule_cause cause;
} harmrule_answer;

typedef struct harmrule_heat_rule {
    harmrule_cause cause;
    uint32_t limit;
    uint32_t back;
    uint32_t length_s;
    uint32_t gap_s;
} harmrule_heat_rule;

typedef struct harmrule_heat_sample {
    uint64_t at_s;
    int64_t degrees;
} harmrule_heat_sample;

typedef struct harmrule_heat {
    uint64_t at_s;
    uint64_t run_s;
    harmrule_side side;
    bool known;
    harmrule_answer answer;
} harmrule_heat;

typedef struct harmrule_wear_rule {
    uint32_t used_most;
    uint32_t again_s;
} harmrule_wear_rule;

typedef struct harmrule_wear_sample {
    uint64_t at_s;
    int64_t used;
    int64_t spare;
    int64_t spare_least;
    int64_t errors;
} harmrule_wear_sample;

typedef struct harmrule_wear {
    uint64_t grew_s;
    int64_t errors;
    bool counted;
    bool grew;
    harmrule_answer answer;
} harmrule_wear;

__attribute__((warn_unused_result)) harmrule_heat_rule harmrule_processor_usual(void);
__attribute__((warn_unused_result)) harmrule_heat_rule harmrule_disk_usual(void);
__attribute__((warn_unused_result)) harmrule_wear_rule harmrule_wear_usual(void);
__attribute__((warn_unused_result)) harmrule_answer harmrule_heat_look(const harmrule_heat_rule *rule, harmrule_heat *heat, const harmrule_heat_sample *sample);
__attribute__((warn_unused_result)) harmrule_answer harmrule_wear_look(const harmrule_wear_rule *rule, harmrule_wear *wear, const harmrule_wear_sample *sample);

#endif
