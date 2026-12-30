#ifndef LIB_FMT_PUSHOFFER_TESTS_PUSHOFFER_KIT_H
#define LIB_FMT_PUSHOFFER_TESTS_PUSHOFFER_KIT_H

#include <stdbool.h>
#include "lib/fmt/pushoffer/pushoffer.h"

enum { PUSHOFFER_KIT_ROOM = 70000 };

typedef struct pushoffer_kit_buf {
    char bytes[PUSHOFFER_KIT_ROOM];
    core_buf_t buf;
} pushoffer_kit_buf;

typedef struct pushoffer_kit_list {
    const char *const *items;
    uint32_t count;
} pushoffer_kit_list;

extern const char pushoffer_kit_zero_id[PUSHOFFER_ID_BYTES + 1];
extern const char pushoffer_kit_aaa_id[PUSHOFFER_ID_BYTES + 1];
extern const char pushoffer_kit_bbb_id[PUSHOFFER_ID_BYTES + 1];

__attribute__((warn_unused_result)) bool pushoffer_kit_init(pushoffer_kit_buf *kit, size_t cap);
void pushoffer_kit_packet(pushoffer_kit_buf *kit, core_str_t body);
void pushoffer_kit_flush(pushoffer_kit_buf *kit);
void pushoffer_kit_command(pushoffer_kit_buf *kit, const char *old_id, const char *new_id, core_str_t name);
__attribute__((warn_unused_result)) core_str_t pushoffer_kit_push(pushoffer_kit_buf *kit, pushoffer_kit_list names, pushoffer_kit_list options);
__attribute__((warn_unused_result)) core_str_t pushoffer_kit_good(pushoffer_kit_buf *kit);
__attribute__((warn_unused_result)) pushoffer_state pushoffer_kit_read(pushoffer_reader *reader, core_str_t bytes);

#endif
