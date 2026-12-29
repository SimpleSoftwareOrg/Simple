#ifndef LIB_DRV_BOXUSE_TESTS_BOXUSEKIT_H
#define LIB_DRV_BOXUSE_TESTS_BOXUSEKIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/drv/boxuse/boxuse.h"

enum { BOXUSEKIT_FILES = 24, BOXUSEKIT_PATH = 96, BOXUSEKIT_NUMBER = 32 };

typedef struct boxusekit_file {
    char path[BOXUSEKIT_PATH];
    const char *text;
    int64_t refusal;
    char number[BOXUSEKIT_NUMBER];
} boxusekit_file;

extern const boxuse_sys boxusekit_sys;
extern const char boxusekit_net[];
extern const uint64_t boxusekit_mib;

void boxusekit_empty(void);
void boxusekit_put(const char *path, const char *text);
void boxusekit_put_group(const char *file, const char *text);
void boxusekit_put_number(const char *file, uint64_t number);
void boxusekit_refuse(const char *path, int64_t refusal);
void boxusekit_fresh(void);
void boxusekit_normal(void);
__attribute__((warn_unused_result)) boxuse_config boxusekit_config(void);
__attribute__((warn_unused_result)) boxuse *boxusekit_begin(void);
__attribute__((warn_unused_result)) const boxuse_figures *boxusekit_report(void);

#endif
