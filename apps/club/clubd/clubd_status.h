#ifndef APPS_CLUB_CLUBD_CLUBD_STATUS_H
#define APPS_CLUB_CLUBD_CLUBD_STATUS_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/base/ports/ports.h"
#include "lib/io/posix_fs/posix_fs.h"
#include "lib/rt/evreplay/evreplay.h"

enum { CLUBD_STATUS_OK = 0, CLUBD_STATUS_FAILED = 1, CLUBD_STATUS_USAGE = 2, CLUBD_STATUS_LINE_BYTES = 192, CLUBD_STATUS_SYSTEMS = 4 };

typedef struct clubd_status_sink {
    void *context;
    bool (*line)(void *context, bool error, core_str_t text);
} clubd_status_sink;

extern const char clubd_status_usage[];

posix_fs_sys_t clubd_status_table(void);
int32_t clubd_status_print(ports_kfs_t files, clubd_status_sink sink, evreplay_report *report);
int32_t clubd_status_main(int32_t count, char **words);
int32_t clubd_dispatch(int32_t count, char **words);

#endif
