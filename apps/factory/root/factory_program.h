#ifndef APPS_FACTORY_ROOT_FACTORY_PROGRAM_H
#define APPS_FACTORY_ROOT_FACTORY_PROGRAM_H

#include <stdbool.h>
#include <stdint.h>

typedef enum {
    FACTORY_PROGRAM_MISSING = 0,
    FACTORY_PROGRAM_REGULAR,
    FACTORY_PROGRAM_OTHER
} factory_program_kind;

typedef struct factory_program_sys {
    uint8_t (*kind_of)(void *ctx, const char *path);
    bool (*can_exec)(void *ctx, const char *path);
} factory_program_sys;

extern const factory_program_sys factory_program_sys_libc;

__attribute__((warn_unused_result)) bool factory_program_runnable(const factory_program_sys *sys, void *ctx, const char *path);

#endif
