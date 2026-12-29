#ifndef LIB_DS_LANDLINE_TESTS_LANDLINE_MODEL_H
#define LIB_DS_LANDLINE_TESTS_LANDLINE_MODEL_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/landline/landline.h"

enum { LANDLINE_MODEL_SEATS = 1200, LANDLINE_MODEL_NOT_CURRENT = 9999 };

typedef struct landline_model_change {
    uint32_t seat;
    uint32_t change;
    uint32_t repair;
    uint32_t alone;
    uint32_t blocker;
    bool held;
} landline_model_change;

typedef struct landline_model_build {
    uint32_t number;
    landline_how how;
    uint32_t main_number;
    uint32_t count;
    uint32_t seats[LANDLINE_MODEL_SEATS];
} landline_model_build;

typedef struct landline_model {
    uint32_t main_number;
    uint32_t newest_seat;
    uint32_t newest_build;
    uint32_t landing;
    uint32_t marks;
    uint32_t landed_count;
    uint32_t count;
    uint32_t waiting;
    uint32_t build_count;
    uint32_t landed[LANDLINE_MODEL_SEATS];
    landline_model_change joined[LANDLINE_CHANGES + 1];
    landline_model_change order[LANDLINE_CHANGES];
    landline_model_build builds[LANDLINE_BUILDS];
} landline_model;

__attribute__((warn_unused_result)) landline_rc landline_model_apply(landline_model *model, const landline_fact *fact);
__attribute__((warn_unused_result)) uint32_t landline_model_tried(const landline_model *model);
__attribute__((warn_unused_result)) bool landline_model_agrees(const landline_model *model, const landline *line);

#endif
