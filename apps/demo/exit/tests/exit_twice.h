#ifndef APPS_DEMO_EXIT_TESTS_EXIT_TWICE_H
#define APPS_DEMO_EXIT_TESTS_EXIT_TWICE_H

#include <stdbool.h>
#include <stdint.h>

#include "apps/demo/exit/tests/exit_crash.h"

enum { EXIT_SECOND_POINTS = 16 };

typedef struct exit_twice_findings {
    exit_crash_findings middle;
    exit_crash_findings last;
    bool second_fired;
} exit_twice_findings;

__attribute__((warn_unused_result)) bool exit_simfs_dead(void);
void exit_twice_first(uint64_t first);
__attribute__((warn_unused_result)) uint64_t exit_twice_open_steps(void);
void exit_twice_second(uint64_t second, exit_twice_findings *found);
__attribute__((warn_unused_result)) bool exit_middle_sound(const exit_twice_findings *found);

#endif
