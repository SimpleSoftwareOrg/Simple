#ifndef LIB_VIEW_SCREENDOC_COMPUTE_SRC_SCREENDOC_COMPUTE_INTERNAL_H
#define LIB_VIEW_SCREENDOC_COMPUTE_SRC_SCREENDOC_COMPUTE_INTERNAL_H

#include "lib/view/screendoc/compute/screendoc_compute.h"

enum { SCREENDOC_NODES_MAX = 128, SCREENDOC_TAKES_MAX = 7, SCREENDOC_FUNCTIONS_MAX = 40, SCREENDOC_LABEL_BYTES = 96 };

typedef enum {
    COMPUTE_BROKEN = 0,
    COMPUTE_TEXT = 1,
    COMPUTE_NUMBER = 2,
    COMPUTE_PLAIN = 4,
    COMPUTE_MONEY = 8,
    COMPUTE_DAY = 16,
    COMPUTE_MOMENT = 32,
    COMPUTE_CLOCK = 64,
    COMPUTE_STATE = 128,
    COMPUTE_SWITCH = 256,
    COMPUTE_SURE = 512,
    COMPUTE_LINK = 1024,
    COMPUTE_LIST = 2048,
    COMPUTE_SERIES = 4096,
    COMPUTE_CASES = 8192
} compute_type;

enum {
    COMPUTE_SHOWN = COMPUTE_TEXT | COMPUTE_CLOCK,
    COMPUTE_COUNTED = COMPUTE_NUMBER | COMPUTE_PLAIN,
    COMPUTE_AMOUNT = COMPUTE_COUNTED | COMPUTE_MONEY,
    COMPUTE_TIMED = COMPUTE_DAY | COMPUTE_MOMENT | COMPUTE_CLOCK,
    COMPUTE_EITHER = COMPUTE_SWITCH | COMPUTE_SURE,
    COMPUTE_SINGLE = COMPUTE_TEXT | COMPUTE_AMOUNT | COMPUTE_TIMED | COMPUTE_STATE | COMPUTE_EITHER
};

enum {
    COMPUTE_SIZE_ANSWER = 0,
    COMPUTE_SIZE_JOINED = 1,
    COMPUTE_SIZE_LONGEST = 2,
    COMPUTE_SIZE_NUMBER = 3,
    COMPUTE_SIZE_DATE = 4,
    COMPUTE_SIZE_SUM = 5,
    COMPUTE_SIZE_TIMES = 6,
    COMPUTE_SIZE_PART = 7,
    COMPUTE_SIZE_TOTAL = 8
};

enum { COMPUTE_NO_DIGIT = 10 };

enum { COMPUTE_MAY = 0, COMPUTE_NEEDED = 1, COMPUTE_WRITTEN = 2 };

typedef enum {
    COMPUTE_NODE_TEXT = 1,
    COMPUTE_NODE_NUMBER = 2,
    COMPUTE_NODE_SWITCH = 3,
    COMPUTE_NODE_PATH = 4,
    COMPUTE_NODE_CALL = 5,
    COMPUTE_NODE_SERIES = 6,
    COMPUTE_NODE_CASES = 7
} compute_node_kind;

typedef struct compute_take {
    const char *name;
    uint32_t types;
    uint32_t flags;
} compute_take;

typedef struct compute_function compute_function;

typedef struct compute_node {
    core_str_t name;
    core_str_t text;
    const json_value_t *json;
    const compute_function *function;
    const rows_field *field;
    const rows_table *table;
    screendoc_bound bound;
    uint32_t shape;
    uint32_t source;
    uint32_t parent;
    uint32_t type;
    uint32_t kind;
    uint32_t stands;
    uint32_t place;
    bool leaf;
    uint8_t reserved[3];
} compute_node;

struct screendoc_compute {
    compute_node nodes[SCREENDOC_NODES_MAX];
    const char *names[SCREENDOC_FUNCTIONS_MAX];
    char label[SCREENDOC_LABEL_BYTES];
    uint32_t count;
    bool broken;
    uint8_t reserved[3];
};

typedef struct compute_job {
    const screendoc_spot *spot;
    screendoc_compute *work;
} compute_job;

typedef enum {
    COMPUTE_BY_NOTHING = 0,
    COMPUTE_BY_FORMAT = 1,
    COMPUTE_BY_SUM = 2,
    COMPUTE_BY_TIMES = 3,
    COMPUTE_BY_DIVIDE = 4,
    COMPUTE_BY_SHARE = 5,
    COMPUTE_BY_COMPARE = 6,
    COMPUTE_BY_CHOOSE = 7,
    COMPUTE_BY_PICK = 8,
    COMPUTE_BY_LIST = 9,
    COMPUTE_BY_ALL = 10
} compute_rule_kind;

struct compute_function {
    const char *name;
    const char *catalog;
    compute_take takes[SCREENDOC_TAKES_MAX];
    uint32_t gives;
    uint32_t size;
    uint32_t rule;
    uint8_t reserved[4];
};

extern const compute_function compute_functions[];
extern const uint32_t compute_function_count;

__attribute__((warn_unused_result)) const compute_function *compute_function_named(core_str_t name);
__attribute__((warn_unused_result)) screendoc_names compute_names_functions(const compute_job *job);
__attribute__((warn_unused_result)) screendoc_names compute_names_takes(const compute_job *job, const compute_function *function);
__attribute__((warn_unused_result)) const compute_take *compute_take_named(const compute_function *function, core_str_t name);

void compute_tell(const compute_job *job, const char *words);
__attribute__((warn_unused_result)) bool compute_only(const compute_job *job, const json_value_t *given, screendoc_names names);
void compute_tell_named(const compute_job *job, screendoc_reason reason);
void compute_bare(const compute_job *job, const compute_node *node);
__attribute__((warn_unused_result)) uint32_t compute_wrong(const compute_job *job, uint32_t node, const char *why);

__attribute__((warn_unused_result)) bool compute_letter(char letter);
__attribute__((warn_unused_result)) uint32_t compute_digit(char letter);
__attribute__((warn_unused_result)) compute_node *compute_add(const compute_job *job, uint32_t parent, core_str_t name);
__attribute__((warn_unused_result)) bool compute_tree(const compute_job *job, const json_value_t *given);
__attribute__((warn_unused_result)) bool compute_expression(const compute_job *job, core_str_t text, uint32_t parent);
__attribute__((warn_unused_result)) compute_node *compute_child(const compute_job *job, uint32_t parent, const char *name);
__attribute__((warn_unused_result)) uint32_t compute_judge(const compute_job *job);

__attribute__((warn_unused_result)) uint32_t compute_rule_sum(const compute_job *job, uint32_t call);
__attribute__((warn_unused_result)) uint32_t compute_rule_times(const compute_job *job, uint32_t call);
__attribute__((warn_unused_result)) uint32_t compute_rule_divide(const compute_job *job, uint32_t call);
__attribute__((warn_unused_result)) uint32_t compute_rule_share(const compute_job *job, uint32_t call);
__attribute__((warn_unused_result)) uint32_t compute_rule_compare(const compute_job *job, uint32_t call);
__attribute__((warn_unused_result)) uint32_t compute_rule_choose(const compute_job *job, uint32_t call);
__attribute__((warn_unused_result)) uint32_t compute_rule_pick(const compute_job *job, uint32_t call);
__attribute__((warn_unused_result)) uint32_t compute_rule_all(const compute_job *job, uint32_t call);
__attribute__((warn_unused_result)) uint32_t compute_rule_list(const compute_job *job, uint32_t call);
__attribute__((warn_unused_result)) uint32_t compute_rule_format(const compute_job *job, uint32_t call);
__attribute__((warn_unused_result)) bool compute_comparable(const compute_job *job, const compute_node *one, const compute_node *other);

#endif
