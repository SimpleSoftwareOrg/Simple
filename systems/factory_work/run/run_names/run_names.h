#ifndef SYSTEMS_FACTORY_WORK_RUN_RUN_NAMES_RUN_NAMES_H
#define SYSTEMS_FACTORY_WORK_RUN_RUN_NAMES_RUN_NAMES_H

#include <stddef.h>
#include <stdint.h>

enum { RUN_NAMES_DIGITS_MAX = 20 };

extern const char run_names_docker[];
extern const char run_names_docker_kill[];
extern const char run_names_work_dir[];

size_t run_names_decimal(uint64_t value, char *out);

#endif
