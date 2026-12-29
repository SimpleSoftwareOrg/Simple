#ifndef LIB_DRV_BOXGROUP_TESTS_BOXGROUPKIT_H
#define LIB_DRV_BOXGROUP_TESTS_BOXGROUPKIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/drv/boxgroup/boxgroup.h"

enum { BOXGROUPKIT_FOLDERS = 640, BOXGROUPKIT_FILES = 8, BOXGROUPKIT_WORDS = 64, BOXGROUPKIT_PATH = 1024 };

typedef struct boxgroupkit_file {
    char name[BOXGROUPKIT_WORDS];
    char text[BOXGROUPKIT_WORDS];
} boxgroupkit_file;

typedef struct boxgroupkit_folder {
    char path[BOXGROUPKIT_PATH];
    uint32_t programs;
    uint32_t killed;
    uint32_t born;
    bool caller;
    char handed[BOXGROUPKIT_WORDS];
    const char *events;
    boxgroupkit_file files[BOXGROUPKIT_FILES];
} boxgroupkit_folder;

typedef struct boxgroupkit {
    boxgroupkit_folder folders[BOXGROUPKIT_FOLDERS];
    uint32_t made;
    const char *controllers;
    core_str_t listed;
    int64_t remove_refusal;
    const char *refused_path;
    int64_t refusal;
    bool kill_is_slow;
    bool caller_was_killed;
    boxgroup group;
} boxgroupkit;

extern const boxgroup_sys boxgroupkit_sys;
extern const char boxgroupkit_parent[];
extern const char boxgroupkit_box[];
extern const boxgroup_limits boxgroupkit_limits;

__attribute__((warn_unused_result)) boxgroupkit *boxgroupkit_world(void);
__attribute__((warn_unused_result)) boxgroup *boxgroupkit_begin(const char *controllers, bool must);
__attribute__((warn_unused_result)) boxgroup *boxgroupkit_again(void);
__attribute__((warn_unused_result)) boxgroupkit_folder *boxgroupkit_find(const char *path);
__attribute__((warn_unused_result)) bool boxgroupkit_add(const char *path, uint32_t programs);
__attribute__((warn_unused_result)) const boxgroupkit_folder *boxgroupkit_start_program(void);
void boxgroupkit_programs_end(void);
__attribute__((warn_unused_result)) const char *boxgroupkit_text(const boxgroupkit_folder *folder, const char *file);
__attribute__((warn_unused_result)) const char *boxgroupkit_caller(void);

#endif
