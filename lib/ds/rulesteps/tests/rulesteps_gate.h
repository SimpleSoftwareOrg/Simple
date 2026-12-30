#ifndef LIB_DS_RULESTEPS_TESTS_RULESTEPS_GATE_H
#define LIB_DS_RULESTEPS_TESTS_RULESTEPS_GATE_H

#include "lib/ds/rulesteps/rulesteps.h"

enum { RULESTEPS_GATE_FLAGS = 76 };

typedef struct rulesteps_gate_flag {
    buildgraph_mode mode;
    rulesteps_kind kind;
    const char *text;
} rulesteps_gate_flag;

extern const rulesteps_gate_flag rulesteps_gate_flags[RULESTEPS_GATE_FLAGS];

#endif
