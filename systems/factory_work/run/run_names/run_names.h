#ifndef SYSTEMS_FACTORY_WORK_RUN_RUN_NAMES_RUN_NAMES_H
#define SYSTEMS_FACTORY_WORK_RUN_RUN_NAMES_RUN_NAMES_H

#include <stddef.h>
#include <stdint.h>

enum { RUN_NAMES_DIGITS_MAX = 20 };

enum {
    RUN_STAGE_NONE = 0, RUN_STAGE_BRIEF = 1, RUN_STAGE_CLONE = 2, RUN_STAGE_RUN = 3, RUN_STAGE_HARVEST = 4, RUN_STAGE_PUBLISH = 5,
    RUN_STAGE_DISCARD = 6
};

extern const char run_names_docker[];
extern const char run_names_docker_kill[];
extern const char run_names_work_dir[];

__attribute__((warn_unused_result)) const char *run_names_docker_of(uint8_t place);
__attribute__((warn_unused_result)) size_t run_names_decimal(uint64_t value, char *out);

#endif
