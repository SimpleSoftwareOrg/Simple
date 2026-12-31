#ifndef LIB_DRV_AGEBOX_TESTS_AGEBOX_KIT_H
#define LIB_DRV_AGEBOX_TESTS_AGEBOX_KIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/drv/agebox/agebox.h"
#include "lib/sim/simclock/simclock.h"
#include "lib/sim/simproc/simproc.h"

enum {
    AGEBOX_KIT_START_MS = 1000,
    AGEBOX_KIT_PROGRAM_FD = 7,
    AGEBOX_KIT_FOLDER_FD = 8,
    AGEBOX_KIT_OPENS = 16,
    AGEBOX_KIT_PLAIN_LEN = 19,
    AGEBOX_KIT_LOCKED_LEN = 28
};

typedef struct agebox_kit_open_note {
    char path[AGEBOX_PATH_BYTES];
    int32_t flags;
} agebox_kit_open_note;

typedef struct agebox_kit_pause_ops {
    void (*on_pause)(void);
} agebox_kit_pause_ops;

typedef struct agebox_kit_state {
    agebox box;
    simproc world;
    simclock_t clock;
    pproc_sys_t sys;
    const char *program_bytes;
    size_t program_size;
    size_t program_pos;
    bool program_zeros;
    int32_t open_error;
    int32_t read_error;
    bool holds_input;
    bool saw_plain;
    uint32_t program_opens;
    uint32_t program_closes;
    uint32_t folder_opens;
    uint32_t folder_closes;
    uint32_t open_count;
    uint32_t last_args;
    uint32_t last_envs;
    agebox_kit_open_note opens[AGEBOX_KIT_OPENS];
    const agebox_kit_pause_ops *on_pause;
} agebox_kit_state;

extern const char agebox_kit_file[];
extern const uint8_t agebox_kit_digest[AGEBOX_DIGEST_BYTES];
extern const char agebox_kit_plain[];
extern const size_t agebox_kit_plain_len;
extern const char agebox_kit_locked[];
extern const size_t agebox_kit_locked_len;
extern const char agebox_kit_opener_one[];
extern const char agebox_kit_opener_two[];
extern const char agebox_kit_opener_three[];

__attribute__((warn_unused_result)) agebox_kit_state *agebox_kit_begin(uint64_t seed);
void agebox_kit_add_defaults(void);
void agebox_kit_add_program(const simproc_program *program);
__attribute__((warn_unused_result)) agebox_config agebox_kit_config(void);
__attribute__((warn_unused_result)) agebox_rc agebox_kit_init(void);
void agebox_kit_pause(void *context, uint64_t milliseconds);
__attribute__((warn_unused_result)) uint64_t agebox_kit_now(void);
__attribute__((warn_unused_result)) bool agebox_kit_zero(const void *bytes, size_t len);
__attribute__((warn_unused_result)) bool agebox_kit_open_flags_clean(void);
__attribute__((warn_unused_result)) agebox_openers agebox_kit_three(void);

#endif
