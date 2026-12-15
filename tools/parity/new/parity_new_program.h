#ifndef TOOLS_PARITY_NEW_PARITY_NEW_PROGRAM_H
#define TOOLS_PARITY_NEW_PARITY_NEW_PROGRAM_H

#include "lib/base/core/buf.h"
#include "lib/io/posix_fs/posix_fs.h"

enum {
    PARITY_NEW_TRANSCRIPT_BYTES = 8388608,
    PARITY_NEW_REPORT_BYTES = 65536,
    PARITY_NEW_SIM_FILES = 8,
    PARITY_NEW_PATH_BYTES = 4096,
    PARITY_NEW_CHUNK_BYTES = 65536
};

typedef enum { PARITY_NEW_EXIT_OK = 0, PARITY_NEW_EXIT_FAIL = 1, PARITY_NEW_EXIT_USAGE = 2 } parity_new_exit;

parity_new_exit parity_new_program(int count, char **arguments, core_buf_t *report);
parity_new_exit parity_new_program_on(int count, char **arguments, core_buf_t *report, const posix_fs_sys_t *system);

#endif
