#ifndef APPS_CLUB_FACE_REACH_FACE_STATES_H
#define APPS_CLUB_FACE_REACH_FACE_STATES_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/view/face/face.h"

enum { FACE_STATES = 14 };

typedef struct face_states_row {
    const face_look *look;
    const char *const *names;
    uint32_t count;
    uint32_t reserved;
} face_states_row;

__attribute__((warn_unused_result)) uint32_t face_states_of(const face_look *look, const char *const **names);
__attribute__((warn_unused_result)) bool face_states_at(uint32_t index, face_states_row *row);

#endif
