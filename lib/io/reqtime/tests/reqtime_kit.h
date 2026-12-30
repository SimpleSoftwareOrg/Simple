#ifndef LIB_IO_REQTIME_TESTS_REQTIME_KIT_H
#define LIB_IO_REQTIME_TESTS_REQTIME_KIT_H

#include "lib/io/reqtime/reqtime.h"

enum { REQTIME_KIT_WALL_S = 1800000000 };

extern reqtime reqtime_kit_times;
extern reqtime_line *reqtime_kit_line;
extern posix_fs_t reqtime_kit_folder;
extern bool reqtime_kit_disk_full;

__attribute__((warn_unused_result)) bool reqtime_kit_start(timerow_kind kind);
__attribute__((warn_unused_result)) bool reqtime_kit_limits(uint64_t day_bytes, uint64_t folder_bytes);
__attribute__((warn_unused_result)) bool reqtime_kit_end(void);
void reqtime_kit_pass(uint32_t micros);
void reqtime_kit_day(void);
void reqtime_kit_wall_back(uint32_t micros);
void reqtime_kit_take(uint32_t conn, const char *bytes);
void reqtime_kit_send(uint32_t conn, const char *bytes);
__attribute__((warn_unused_result)) const timerow *reqtime_kit_close(uint32_t conn);
void reqtime_kit_row(void);
__attribute__((warn_unused_result)) bool reqtime_kit_subfolder(const char *name);
__attribute__((warn_unused_result)) bool reqtime_kit_unreadable(const char *name);
__attribute__((warn_unused_result)) uint64_t reqtime_kit_size(const char *name);
__attribute__((warn_unused_result)) uint32_t reqtime_kit_count(void);

#endif
