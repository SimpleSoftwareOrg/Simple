#ifndef TOOLS_E2E_APP_E2E_PROGRAM_H
#define TOOLS_E2E_APP_E2E_PROGRAM_H

#include "lib/base/core/buf.h"
#include "lib/io/posix_fs/posix_fs.h"

enum {
    E2E_TRANSCRIPT_BYTES = 8388608,
    E2E_REPORT_BYTES = 65536,
    E2E_SIM_FILES = 8,
    E2E_PATH_BYTES = 4096,
    E2E_CHUNK_BYTES = 65536
};

typedef enum { E2E_EXIT_OK = 0, E2E_EXIT_FAIL = 1, E2E_EXIT_USAGE = 2 } e2e_exit;

e2e_exit e2e_program(int count, char **arguments, core_buf_t *report);
e2e_exit e2e_program_on(int count, char **arguments, core_buf_t *report, const posix_fs_sys_t *system);

#endif
