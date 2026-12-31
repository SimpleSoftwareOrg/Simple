#ifndef LIB_DRV_AGEBOX_AGEBOX_H
#define LIB_DRV_AGEBOX_AGEBOX_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/base/ports/ports.h"
#include "lib/io/posix_proc/posix_proc.h"

enum {
    AGEBOX_CLEAR_BYTES = 1048576,
    AGEBOX_LOCKED_BYTES = 1179648,
    AGEBOX_OPENERS = 32,
    AGEBOX_OPENER_BYTES = 2560,
    AGEBOX_PATH_BYTES = 1024,
    AGEBOX_PROGRAM_BYTES = 33554432,
    AGEBOX_DIGEST_BYTES = 32,
    AGEBOX_WORK_BYTES = 65536,
    AGEBOX_WORDS = 2 * AGEBOX_OPENERS + 2,
    AGEBOX_WAIT_MS = 10000,
    AGEBOX_PAUSE_MS = 2
};

typedef enum agebox_rc {
    AGEBOX_OK = 0,
    AGEBOX_WRONG_CALL,
    AGEBOX_BUSY,
    AGEBOX_OTHER_PROGRAM,
    AGEBOX_BAD_OPENER,
    AGEBOX_TOO_MUCH,
    AGEBOX_OTHER_FORM,
    AGEBOX_NOT_STARTED,
    AGEBOX_TOO_LATE,
    AGEBOX_REFUSED,
    AGEBOX_BROKEN
} agebox_rc;

typedef struct agebox_pause_ops {
    void (*pause)(void *context, uint64_t milliseconds);
} agebox_pause_ops;

typedef struct agebox_config {
    const pproc_sys_t *sys;
    void *sys_context;
    ports_clock_t clock;
    const agebox_pause_ops *pause;
    void *pause_context;
    const char *program;
    const char *own_opener;
    const char *folder;
    uint8_t digest[AGEBOX_DIGEST_BYTES];
} agebox_config;

typedef struct agebox_openers {
    const core_str_t *rows;
    uint32_t count;
} agebox_openers;

typedef struct agebox_room {
    unsigned char *bytes;
    size_t cap;
    size_t len;
} agebox_room;

typedef struct agebox {
    agebox_config config;
    pproc_t program;
    bool ready;
    bool busy;
    char program_path[AGEBOX_PATH_BYTES];
    char own_path[AGEBOX_PATH_BYTES];
    char folder_path[AGEBOX_PATH_BYTES];
    char openers[AGEBOX_OPENERS][AGEBOX_OPENER_BYTES + 1];
    char *words[AGEBOX_WORDS];
    unsigned char work[AGEBOX_WORK_BYTES];
} agebox;

__attribute__((warn_unused_result)) agebox_rc agebox_init(agebox *box, const agebox_config *config);
__attribute__((warn_unused_result)) agebox_rc agebox_lock(agebox *box, core_str_t clear, const agebox_openers *openers, agebox_room *locked);
__attribute__((warn_unused_result)) agebox_rc agebox_open(agebox *box, core_str_t locked, agebox_room *clear);
void agebox_wipe(void *bytes, size_t len);

#endif
