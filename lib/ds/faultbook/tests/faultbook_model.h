#ifndef LIB_DS_FAULTBOOK_TESTS_FAULTBOOK_MODEL_H
#define LIB_DS_FAULTBOOK_TESTS_FAULTBOOK_MODEL_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/faultbook/faultbook.h"

enum { FAULTBOOK_MODEL_FACTS = 1000, FAULTBOOK_MODEL_ITEMS = 2100, FAULTBOOK_MODEL_KINDS = 4, FAULTBOOK_MODEL_PROJECTS = 3 };

typedef struct faultbook_model_fault {
    faultbook_fact opening;
    faultbook_fact answer;
    uint64_t earlier;
    uint64_t other;
    uint64_t kind;
    uint64_t writer;
    uint64_t check;
    uint64_t yes;
    uint64_t until_us;
    uint64_t closed_us;
    uint64_t closing;
    uint32_t tree;
    uint32_t item;
    uint32_t guard_in;
    uint32_t guard_at;
    uint32_t opened_at;
    uint32_t joined_at;
    uint32_t answered_at;
    uint32_t dropped_at;
    uint32_t proven_at;
    uint32_t failed_at;
    faultbook_how how;
} faultbook_model_fault;

typedef struct faultbook_model_sweep {
    faultbook_sweep_state state;
    uint64_t second;
    uint64_t asked_us;
    uint64_t round;
} faultbook_model_sweep;

typedef struct faultbook_model {
    uint32_t step;
    uint32_t count;
    uint64_t closings;
    uint64_t now_us;
    faultbook_fact facts[FAULTBOOK_MODEL_FACTS + 1];
    uint32_t went_at[FAULTBOOK_MODEL_ITEMS];
    uint32_t waited_at[FAULTBOOK_MODEL_ITEMS];
    uint32_t back_at[FAULTBOOK_MODEL_ITEMS];
    uint32_t ended_at[FAULTBOOK_MODEL_ITEMS];
    faultbook_model_fault faults[FAULTBOOK_MODEL_FACTS];
    faultbook_model_sweep sweeps[FAULTBOOK_MODEL_KINDS + 1][FAULTBOOK_MODEL_PROJECTS + 1];
} faultbook_model;

typedef struct faultbook_model_pair {
    const faultbook_model_fault *first;
    const faultbook_model_fault *second;
} faultbook_model_pair;

__attribute__((warn_unused_result)) uint32_t faultbook_model_id(faultbook_item item);
__attribute__((warn_unused_result)) faultbook_item faultbook_model_item(uint32_t ident);
__attribute__((warn_unused_result)) faultbook_fact faultbook_model_draw(const faultbook_model *model, uint64_t bits);
__attribute__((warn_unused_result)) faultbook_rc faultbook_model_apply(faultbook_model *model, const faultbook_fact *fact);
__attribute__((warn_unused_result)) faultbook_rc faultbook_model_judge(const faultbook_model *model, const faultbook_model_fault *fault);
__attribute__((warn_unused_result)) bool faultbook_model_is_held(const faultbook_model_fault *fault);
__attribute__((warn_unused_result)) bool faultbook_model_is_answered(const faultbook_model_fault *fault);
__attribute__((warn_unused_result)) faultbook_control faultbook_model_control(const faultbook_model_fault *fault);
__attribute__((warn_unused_result)) faultbook_landing faultbook_model_landing(const faultbook_model *model, uint32_t ident);
__attribute__((warn_unused_result)) uint32_t faultbook_model_guard(const faultbook_model *model, const faultbook_model_fault *fault);
__attribute__((warn_unused_result)) bool faultbook_model_counts(const faultbook_model_fault *fault, uint64_t kind);
__attribute__((warn_unused_result)) bool faultbook_model_pairs(const faultbook_model *model, uint64_t kind, uint32_t project, faultbook_model_pair *pair);
__attribute__((warn_unused_result)) bool faultbook_model_agrees(const faultbook_model *model, const faultbook *book);
__attribute__((warn_unused_result)) bool faultbook_model_step(faultbook_model *model, faultbook *book, const faultbook_fact *fact);
__attribute__((warn_unused_result)) bool faultbook_model_replays(const faultbook_model *model, const faultbook *book);

#endif
