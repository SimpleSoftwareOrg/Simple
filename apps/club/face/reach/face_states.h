#ifndef APPS_CLUB_FACE_REACH_FACE_STATES_H
#define APPS_CLUB_FACE_REACH_FACE_STATES_H

#include <stdint.h>

#include "lib/view/face/face.h"

enum { FACE_STATES = 14 };

__attribute__((warn_unused_result)) uint32_t face_states_of(const face_look *look, const char *const **names);

#endif
