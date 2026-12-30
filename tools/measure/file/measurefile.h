#ifndef TOOLS_MEASURE_FILE_MEASUREFILE_H
#define TOOLS_MEASURE_FILE_MEASUREFILE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/base/ports/ports.h"
#include "lib/mod/measure/catalog/measure_catalog.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/rt/evdecl/evdecl.h"
#include "lib/rt/rawfile/rawfile.h"

enum {
    MEASUREFILE_SAID = 1,
    MEASUREFILE_OWN = 2,
    MEASUREFILE_FIRST_KIND = EV_SCOPE_FIRST_SUBSYSTEM * EV_SCOPE_KINDS,
    MEASUREFILE_GROUP_BYTES = 49152,
    MEASUREFILE_FIRST_GROUP_BYTES = RAWFILE_FIRST_GROUP_MAX - RAWFILE_COMMIT_BYTES,
    MEASUREFILE_GROUP_MS = 10000,
    MEASUREFILE_SOURCES = 64,
    MEASUREFILE_SOURCE_BYTES = sizeof(measure_source) + MEASURE_LABEL_MOST,
    MEASUREFILE_NAME_MOST = 32,
    MEASUREFILE_REMOVED = 2,
    MEASUREFILE_PAGE = 8
};

typedef struct measurefile_settings {
    ports_kfs_t folder;
    ports_random_t random;
    uint32_t hours;
    uint64_t bytes_most;
    uint64_t bytes_free;
} measurefile_settings;

typedef struct measurefile_source {
    ev_head head;
    uint64_t used;
    unsigned char payload[MEASUREFILE_SOURCE_BYTES];
} measurefile_source;

typedef struct measurefile_found {
    char name[MEASUREFILE_NAME_MOST + 1];
    int64_t at_ms;
    uint64_t size;
} measurefile_found;

typedef struct measurefile_folder {
    uint64_t bytes;
    uint32_t start;
    uint32_t count;
    measurefile_found oldest[MEASUREFILE_REMOVED];
    ports_kfs_dirent_t page[MEASUREFILE_PAGE];
} measurefile_folder;

typedef struct measurefile {
    measurefile_settings settings;
    int64_t now_ms;
    int64_t begun_ms;
    int64_t tidied_ms;
    uint64_t number;
    uint64_t number_written;
    uint64_t own_number;
    uint64_t lost;
    uint64_t lost_told;
    uint64_t lost_waiting;
    uint64_t records;
    uint32_t start;
    uint32_t own;
    uint32_t sources;
    uint32_t used;
    uint32_t waiting;
    uint32_t said;
    char name[MEASUREFILE_NAME_MOST + 1];
    rawfile raw;
    rawfile_guard guard;
    measurefile_folder seen;
    measurefile_source source[MEASUREFILE_SOURCES];
    _Alignas(EV_ALIGN) unsigned char group[MEASUREFILE_GROUP_BYTES + RAWFILE_COMMIT_BYTES];
    _Alignas(EV_ALIGN) unsigned char window[RAWFILE_MIN_GROUP_BYTES + RAWFILE_COMMIT_BYTES];
} measurefile;

void measurefile_open(measurefile *file, const measurefile_settings *settings, int64_t now_ms);
void measurefile_turn(measurefile *file, int64_t now_ms);
void measurefile_add(measurefile *file, const ev_head *head, const unsigned char *payload);
void measurefile_close(measurefile *file);

uint16_t measurefile_kind(const ev_entry *entry);
bool measurefile_name_write(core_buf_t *into, int64_t at_ms, uint32_t start);
bool measurefile_name_read(core_str_t name, int64_t *at_ms, uint32_t *start);

#endif
