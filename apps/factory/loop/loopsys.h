#ifndef APPS_FACTORY_LOOP_LOOPSYS_H
#define APPS_FACTORY_LOOP_LOOPSYS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "apps/factory/loop/change/loopworld.h"
#include "apps/factory/loop/clean/looptree.h"
#include "lib/io/posix_clock/posix_clock.h"
#include "lib/io/posix_flock/posix_flock.h"
#include "lib/io/posix_fs/posix_fs.h"
#include "lib/io/posix_proc/posix_proc.h"

enum { LOOPSYS_PATH_BYTES = 4096, LOOPSYS_NAME_BYTES = 64, LOOPSYS_OUT_BYTES = 8388608, LOOPSYS_ERR_BYTES = 65536 };

typedef struct loopsys_pipe {
    char *text;
    size_t capacity;
    size_t length;
    bool ended;
    bool spilled;
} loopsys_pipe;

enum { LOOPSYS_PRIORITY_CPU = 1, LOOPSYS_PRIORITY_DISK = 2 };

typedef struct loopsys_beside {
    pproc_t process;
    uint8_t priority_missed;
    bool at_work;
    bool left;
} loopsys_beside;

typedef struct loopsys {
    loopworld world;
    char *const *environment;
    posix_fs_t home;
    posix_fs_t folder;
    posix_clock_t clock;
    pflock lock;
    pproc_t process;
    loopsys_beside beside;
    const char *own;
    loopsys_pipe out;
    loopsys_pipe err;
    int32_t here;
    bool folder_open;
    char home_path[LOOPSYS_PATH_BYTES];
    char path[LOOPSYS_PATH_BYTES];
    char other[LOOPSYS_PATH_BYTES];
    char out_text[LOOPSYS_OUT_BYTES];
    char err_text[LOOPSYS_ERR_BYTES];
    looptree tree;
} loopsys;

void loopsys_init(loopsys *system, char *const *environment);
__attribute__((warn_unused_result)) bool loopsys_open(loopsys *system, const char *home);
void loopsys_close(loopsys *system);
__attribute__((warn_unused_result)) bool loopsys_lock(loopsys *system);
__attribute__((warn_unused_result)) bool loopsys_catch_signals(void);
__attribute__((warn_unused_result)) bool loopsys_is_beside(int32_t count, char *const *words);
__attribute__((warn_unused_result)) int32_t loopsys_clear_here(loopsys *system, char *const *words);
__attribute__((warn_unused_result)) bool loopsys_run(void *context, const loopcommand *command, loopworld_answer *answer);

#endif
