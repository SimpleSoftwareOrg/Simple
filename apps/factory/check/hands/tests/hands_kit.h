#ifndef APPS_FACTORY_CHECK_HANDS_TESTS_HANDS_KIT_H
#define APPS_FACTORY_CHECK_HANDS_TESTS_HANDS_KIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "apps/factory/check/hands/hands_io.h"

enum {
    HANDS_KIT_ARGS_BUF = 4096,
    HANDS_KIT_TEXT_BUF = 131072,
    HANDS_KIT_DIR_BUF = 256,
    HANDS_KIT_GROUP_BYTES = 1048576
};

typedef struct hands_kit_args {
    char bytes[HANDS_KIT_ARGS_BUF];
    uint32_t used;
    uint32_t count;
} hands_kit_args;

typedef struct hands_kit_start_spec {
    uint64_t run_id;
    const char *program;
    const char *cwd;
    const char *cred;
    const hands_kit_args *args;
} hands_kit_start_spec;

typedef struct hands_kit_event {
    uint16_t system;
    uint16_t kind;
    uint64_t seq;
    const void *payload;
    uint32_t len;
} hands_kit_event;

typedef struct hands_kit_sample {
    const char *program;
    uint64_t seq;
    const char *val;
    const char *arg;
    const char *env;
    uint8_t cred;
    uint8_t reason;
} hands_kit_sample;

typedef struct hands_kit_log {
    unsigned char *group;
    uint32_t group_cap;
    uint32_t group_used;
    uint32_t records;
    rawfile file;
    rawfile_guard guard;
    ports_kfs_t files;
} hands_kit_log;

void hands_kit_make_args(const procd_program *row, uint64_t run_id, uint32_t variant, hands_kit_args *out);
void hands_kit_add_arg(hands_kit_args *out, const char *text);
__attribute__((warn_unused_result)) uint32_t hands_kit_pack_start(unsigned char *out, uint32_t cap, const hands_kit_start_spec *spec);
__attribute__((warn_unused_result)) bool hands_kit_log_begin(hands_kit_log *log, ports_kfs_t files, unsigned char *group, uint32_t group_cap);
__attribute__((warn_unused_result)) bool hands_kit_log_event(hands_kit_log *log, const hands_kit_event *item);
__attribute__((warn_unused_result)) bool hands_kit_log_finish(hands_kit_log *log);
__attribute__((warn_unused_result)) bool hands_kit_make_temp_dir(char *out, size_t cap);
__attribute__((warn_unused_result)) bool hands_kit_write_file(const char *path, const char *data, size_t len);
__attribute__((warn_unused_result)) bool hands_kit_read_stream(FILE *file, char *out, size_t cap, size_t *used);
__attribute__((warn_unused_result)) bool hands_kit_contains(const char *hay, size_t hay_len, const char *needle);
__attribute__((warn_unused_result)) bool hands_kit_add_sample(hands_list *list, const hands_kit_sample *sample);

#endif
