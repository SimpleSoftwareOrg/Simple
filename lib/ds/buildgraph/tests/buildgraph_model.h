#ifndef LIB_DS_BUILDGRAPH_TESTS_BUILDGRAPH_MODEL_H
#define LIB_DS_BUILDGRAPH_TESTS_BUILDGRAPH_MODEL_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/buildgraph/buildgraph.h"

enum { BUILDGRAPH_MODEL_SLOTS = 24 };

typedef struct buildgraph_model {
    const char *packages[BUILDGRAPH_MODEL_SLOTS];
    const char *names[BUILDGRAPH_MODEL_SLOTS];
    bool wants[BUILDGRAPH_MODEL_SLOTS][BUILDGRAPH_MODEL_SLOTS];
    uint32_t row_of[BUILDGRAPH_MODEL_SLOTS];
    uint32_t slot_of[BUILDGRAPH_MODEL_SLOTS];
    uint32_t count;
    bool edges[BUILDGRAPH_MODEL_SLOTS][BUILDGRAPH_MODEL_SLOTS];
    bool reach[BUILDGRAPH_MODEL_SLOTS][BUILDGRAPH_MODEL_SLOTS];
} buildgraph_model;

void buildgraph_model_clear(buildgraph_model *model);
void buildgraph_model_put(buildgraph_model *model, uint32_t slot, const char *package, const char *name);
void buildgraph_model_use(buildgraph_model *model, uint32_t from, uint32_t onto);
void buildgraph_model_drop(buildgraph_model *model, uint32_t slot);
__attribute__((warn_unused_result)) bool buildgraph_model_place(buildgraph_model *model, const buildgraph *graph);
__attribute__((warn_unused_result)) bool buildgraph_model_in_circle(const buildgraph_model *model);
__attribute__((warn_unused_result)) bool buildgraph_model_users_hold(const buildgraph_model *model, const buildgraph *graph, buildgraph_set *set);
__attribute__((warn_unused_result)) bool buildgraph_model_needs_hold(const buildgraph_model *model, const buildgraph *graph, buildgraph_set *set);
__attribute__((warn_unused_result)) bool buildgraph_model_parents_hold(const buildgraph_model *model, const buildgraph *graph, buildgraph_set *set);
__attribute__((warn_unused_result)) bool buildgraph_model_marks_hold(const buildgraph_model *model, const buildgraph *graph);
__attribute__((warn_unused_result)) bool buildgraph_model_circle_holds(const buildgraph_model *model, const buildgraph *graph);

#endif
