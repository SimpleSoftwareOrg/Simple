#ifndef APPS_CLUB_SCREENS_CLUBD_PROGRAM_H
#define APPS_CLUB_SCREENS_CLUBD_PROGRAM_H

#include "lib/view/screenfile/screenfile.h"

enum { CLUBD_PROGRAM_LOOKS = 32 };

typedef struct clubd_program_room {
    screenfile_program program;
    screenblock_rights rights;
    screenblock_read_need needs[CLUBD_PROGRAM_LOOKS];
} clubd_program_room;

void clubd_program_open(clubd_program_room *room);
__attribute__((warn_unused_result)) const screenfile_program *clubd_program(void);

#endif
