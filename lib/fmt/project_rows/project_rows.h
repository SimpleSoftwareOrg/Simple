#ifndef LIB_FMT_PROJECT_ROWS_PROJECT_ROWS_H
#define LIB_FMT_PROJECT_ROWS_PROJECT_ROWS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum { PROJECT_ROWS_FIRST = 1, PROJECT_ROWS_NAME_BYTES = 48 };

typedef enum project_rows_own {
    PROJECT_ROWS_DOCKER = 0,
    PROJECT_ROWS_DOCKER_SECOND,
    PROJECT_ROWS_HARVEST,
    PROJECT_ROWS_HARVEST_AGAIN,
    PROJECT_ROWS_CLONE,
    PROJECT_ROWS_GATE,
    PROJECT_ROWS_ISSUE,
    PROJECT_ROWS_ISSUES,
    PROJECT_ROWS_REF,
    PROJECT_ROWS_PUSH,
    PROJECT_ROWS_FETCH,
    PROJECT_ROWS_FIND,
    PROJECT_ROWS_MAKE,
    PROJECT_ROWS_PULL,
    PROJECT_ROWS_DOCKER_THIRD,
    PROJECT_ROWS_DOCKER_FOURTH,
    PROJECT_ROWS_OWN
} project_rows_own;

extern const char *const project_rows_programs[PROJECT_ROWS_OWN];

__attribute__((warn_unused_result)) bool project_rows_own_name(const char *program);
__attribute__((warn_unused_result)) bool project_rows_place(const char *folder, uint32_t project, char *into, size_t room);
__attribute__((warn_unused_result)) bool project_rows_name(const char *program, uint32_t project, char *into, size_t room);

#endif
