#ifndef APPS_CLUB_CLUBD_CLUBD_STATUS_H
#define APPS_CLUB_CLUBD_CLUBD_STATUS_H

#include <stdbool.h>
#include <stdint.h>

#include "apps/club/clubd/clubd_replay.h"
#include "lib/base/ports/ports.h"
#include "lib/io/posix_fs/posix_fs.h"
#include "lib/rt/evreplay/evreplay.h"

enum { CLUBD_STATUS_SYSTEMS = 4 };

typedef struct clubd_read_command {
    const char *word;
    const char *usage;
    const char *title;
    int32_t (*print)(ports_kfs_t files, clubd_status_sink sink);
} clubd_read_command;

extern const char clubd_status_usage[];

__attribute__((warn_unused_result)) posix_fs_sys_t clubd_status_table(void);
__attribute__((warn_unused_result)) int32_t clubd_status_print(ports_kfs_t files, clubd_status_sink sink, evreplay_report *report);
__attribute__((warn_unused_result)) int32_t clubd_read(const clubd_read_command *command, int32_t count, char **words);
__attribute__((warn_unused_result)) int32_t clubd_dispatch(int32_t count, char **words);

#endif
