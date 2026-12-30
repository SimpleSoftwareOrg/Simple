#ifndef APPS_CLUB_CLUBD_TESTS_LOOK_KIT_H
#define APPS_CLUB_CLUBD_TESTS_LOOK_KIT_H

#include <stdbool.h>
#include <stdint.h>

enum { LOOK_KIT_SEATS = 4, LOOK_KIT_STEPS = 256 };

__attribute__((warn_unused_result)) bool clubd_look_kit_begin(uint32_t seat, const char *address, uint32_t person);
__attribute__((warn_unused_result)) bool look_kit_step(uint32_t seat);
__attribute__((warn_unused_result)) bool look_kit_finish(uint32_t seat);
__attribute__((warn_unused_result)) uint32_t look_kit_steps(uint32_t seat);
__attribute__((warn_unused_result)) const char *clubd_look_kit_lines(uint32_t seat);

#endif
