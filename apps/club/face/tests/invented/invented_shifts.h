#ifndef APPS_CLUB_FACE_TESTS_INVENTED_INVENTED_SHIFTS_H
#define APPS_CLUB_FACE_TESTS_INVENTED_INVENTED_SHIFTS_H

#include <stdbool.h>

#include "apps/club/face/tests/invented/invented.h"
#include "systems/venue/shared/venue_people/venue_people.h"
#include "systems/venue/staff/shifts/shifts.h"

extern const invented_family invented_family_shifts;

__attribute__((warn_unused_result)) bool invented_shifts_people(venue_people_people *people);
__attribute__((warn_unused_result)) bool invented_shifts_fill(invented_words words, shifts_roster *roster);

#endif
