#ifndef APPS_CLUB_FACE_FACE_STATES_H
#define APPS_CLUB_FACE_FACE_STATES_H

#include <stdint.h>

#include "lib/view/face/face.h"

enum { FACE_STATES = 13 };

uint32_t face_states_of(const face_look *look, const char *const **names);

#endif
