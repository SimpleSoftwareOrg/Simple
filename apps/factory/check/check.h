#ifndef APPS_FACTORY_CHECK_CHECK_H
#define APPS_FACTORY_CHECK_CHECK_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#include "lib/base/ports/ports.h"
#include "lib/rt/evhost/evhost.h"
#include "lib/rt/evreplay/evreplay.h"
#include "lib/rt/rawfile/rawfile.h"

enum {
    CHECK_KINDS = 2048,
    CHECK_SILENT = 256,
    CHECK_BLOB_BYTES = 1048576,
    CHECK_BLOB_WINDOWS = 2,
    CHECK_LEAST_STEPS = 1000,
    CHECK_PATH = 1024
};

typedef enum { CHECK_SAME = 0, CHECK_DIFFERENT, CHECK_NOT_PROVEN, CHECK_USAGE } check_verdict;

typedef struct check_blobs {
    ports_kfs_t files;
    uint32_t next;
    uint32_t reserved;
    uint64_t missing;
    _Alignas(16) unsigned char content[CHECK_BLOB_WINDOWS][CHECK_BLOB_BYTES];
} check_blobs;

typedef struct check_input {
    const evhost_config *host;
    ports_kfs_t files;
    ports_kfs_t blobs;
    uint64_t least_steps;
} check_input;

typedef struct check_place {
    bool found;
    bool unknown_kind;
    uint16_t system;
    uint16_t kind;
    uint32_t reserved;
    uint64_t seq;
    uint64_t offset;
    const char *kind_name;
    const char *field_name;
} check_place;

typedef struct check_silent {
    const char *module;
    const char *kind;
} check_silent;

typedef struct check_report {
    check_verdict verdict;
    evreplay_report replay;
    check_place place;
    uint64_t handlers;
    uint64_t missing_blobs;
    uint32_t silent_count;
    uint32_t reserved;
    check_silent silent[CHECK_SILENT];
} check_report;

typedef struct check_work {
    evreplay replay;
    rawfile_guard guard;
    rawfile file;
    check_blobs blobs;
    uint64_t seen[CHECK_KINDS];
} check_work;

__attribute__((warn_unused_result)) const unsigned char *check_blob(void *context, const unsigned char *hash, uint32_t *bytes);
__attribute__((warn_unused_result)) check_verdict check_replay(check_work *work, const check_input *input, check_report *report);
__attribute__((warn_unused_result)) bool check_look(check_work *work, const check_input *input, check_report *report);
void check_say(FILE *out, const check_report *report, const ev_application *application);
__attribute__((warn_unused_result)) int32_t check_main(check_work *work, const evhost_config *host, int32_t count, char *const *words);

#endif
