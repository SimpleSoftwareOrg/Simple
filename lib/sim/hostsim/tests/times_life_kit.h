#ifndef LIB_SIM_HOSTSIM_TESTS_TIMES_LIFE_KIT_H
#define LIB_SIM_HOSTSIM_TESTS_TIMES_LIFE_KIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/io/reqtime/row/timelife.h"
#include "lib/io/reqtime/row/timerow.h"
#include "lib/sim/hostsim/tests/j1.h"

enum {
    TIMES_FX_PATH_BYTES = 512,
    TIMES_FX_ROWS = 512,
    TIMES_FX_LIVES = 8,
    TIMES_FX_FOLDER_MODE = 0700,
    TIMES_FX_AFTER_MS = 11000,
    TIMES_FX_SLICES = 40
};

typedef enum { TIMES_FX_FOLDER_GIVEN = 0, TIMES_FX_FOLDER_REFUSED, TIMES_FX_FOLDER_ABSENT } times_fx_folder_kind;

typedef struct times_fx_state {
    times_fx_folder_kind folder;
    bool disk_full;
    int64_t micros_a_look;
    int64_t micros_more;
    uint32_t folders_opened;
    uint32_t folder_mode;
    uint32_t folder_writes;
    uint32_t folder_syncs;
    char path_of_folder[TIMES_FX_PATH_BYTES];
    timerow rows[TIMES_FX_ROWS];
    timelife lives[TIMES_FX_LIVES];
    uint32_t lives_read;
    uint32_t slices_left;
    uint32_t slices_beside_a_call;
    uint32_t client_that_waits;
} times_fx_state;

extern times_fx_state times_fx;

__attribute__((warn_unused_result)) bool times_fx_ready(bool wanted);
__attribute__((warn_unused_result)) bool times_fx_answered(uint32_t client);
__attribute__((warn_unused_result)) bool times_fx_running(void);
__attribute__((warn_unused_result)) bool times_fx_served(void);
__attribute__((warn_unused_result)) bool times_fx_call_then_wait(void);
__attribute__((warn_unused_result)) bool times_fx_answered_and_no_room(void);
__attribute__((warn_unused_result)) bool times_fx_served_and_stopped(bool from_a_file, size_t *bytes);
__attribute__((warn_unused_result)) uint32_t times_fx_rows_read(void);
void times_fx_end(void);
void times_fx_stopped_in_order(void);

#endif
