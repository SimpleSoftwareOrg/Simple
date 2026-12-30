#ifndef LIB_RT_EVSAVED_EVSAVED_H
#define LIB_RT_EVSAVED_EVSAVED_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/base/ports/ports.h"

enum {
    EVSAVED_VERSION = 1,
    EVSAVED_HEAD_BYTES = 128,
    EVSAVED_PART_HEAD_BYTES = 64,
    EVSAVED_PART_END_BYTES = 8,
    EVSAVED_END_BYTES = 32,
    EVSAVED_KEY_BYTES = 32,
    EVSAVED_NAME_MOST = 47,
    EVSAVED_PARTS_MOST = 512,
    EVSAVED_PART_MOST = 67108864,
    EVSAVED_WINDOW_LEAST = 128,
    EVSAVED_WINDOW_MOST = 1048576,
    EVSAVED_FILES = 2,
    EVSAVED_FILE_MODE = 0600
};

typedef enum {
    EVSAVED_OK = 0,
    EVSAVED_MORE,
    EVSAVED_ARG,
    EVSAVED_NONE,
    EVSAVED_SMALL,
    EVSAVED_NO_SPACE,
    EVSAVED_IO
} evsaved_rc;

typedef enum { EVSAVED_NEW = 0, EVSAVED_LOOKED, EVSAVED_WRITING } evsaved_state;

typedef struct evsaved_head {
    uint64_t offset;
    uint64_t group;
    uint64_t records;
    uint32_t group_crc;
    uint32_t parts;
    unsigned char key[EVSAVED_KEY_BYTES];
} evsaved_head;

typedef struct evsaved_input {
    core_str_t name;
    const unsigned char *bytes;
    uint32_t count;
} evsaved_input;

typedef struct evsaved_room {
    unsigned char *bytes;
    uint32_t cap;
} evsaved_room;

typedef struct evsaved_reading {
    uint64_t place;
    uint64_t end;
    uint32_t file;
    uint32_t index;
} evsaved_reading;

typedef struct evsaved {
    ports_kfs_t files;
    unsigned char *window;
    uint32_t window_bytes;
    uint32_t used;
    uint64_t written;
    evsaved_state state;
    uint32_t parts;
    uint32_t head_crc;
    uint32_t index;
    uint32_t place;
    uint32_t count;
    uint32_t sum;
    uint32_t next;
    uint32_t good;
    uint32_t good_parts;
    evsaved_reading reading;
} evsaved;

__attribute__((warn_unused_result)) bool evsaved_init(evsaved *saved, ports_kfs_t files, unsigned char *window, uint32_t window_bytes);
__attribute__((warn_unused_result)) evsaved_rc evsaved_find(evsaved *saved, const unsigned char key[EVSAVED_KEY_BYTES], evsaved_head *found);
__attribute__((warn_unused_result)) evsaved_rc evsaved_read_part(evsaved *saved, core_str_t name, evsaved_room into, uint32_t *count);
__attribute__((warn_unused_result)) evsaved_rc evsaved_begin(evsaved *saved, const evsaved_head *head);
__attribute__((warn_unused_result)) evsaved_rc evsaved_part(evsaved *saved, const evsaved_input *part);
__attribute__((warn_unused_result)) evsaved_rc evsaved_end(evsaved *saved);

#endif
