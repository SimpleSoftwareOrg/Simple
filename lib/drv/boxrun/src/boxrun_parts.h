#ifndef LIB_DRV_BOXRUN_SRC_BOXRUN_PARTS_H
#define LIB_DRV_BOXRUN_SRC_BOXRUN_PARTS_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/drv/boxkeep/boxkeep.h"
#include "lib/drv/boxrun/boxrun.h"
#include "lib/io/posix_clock/posix_clock.h"
#include "lib/io/posix_flock/posix_flock.h"
#include "lib/io/posix_fs/posix_fs.h"

typedef enum boxrun_word { BOXRUN_NONE = 0, BOXRUN_START, BOXRUN_STAY, BOXRUN_SETTLE } boxrun_word;

typedef struct boxrun {
    boxrun_word word;
    const char *folder;
    attemptfile_key key;
    posix_fs_t files;
    posix_clock_t clock;
    pflock lock;
    uint32_t turns;
    boxkeep keep;
} boxrun;

bool boxrun_read_call(boxrun *run, int32_t count, char *const *words);
int32_t boxrun_open(boxrun *run, boxkeep_config *config);
int32_t boxrun_begin(boxrun *run);
int32_t boxrun_turns(boxrun *run);
int32_t boxrun_detach(boxrun *run);
bool boxrun_halted(const boxrun *run);
bool boxrun_own_signals(void);
void boxrun_forget_environment(void);

#endif
