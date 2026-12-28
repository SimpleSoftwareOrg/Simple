#ifndef TOOLS_DESIGN_STEP_DESIGNSTEP_H
#define TOOLS_DESIGN_STEP_DESIGNSTEP_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/checkreport/checkreport.h"
#include "lib/fmt/designform/designform.h"
#include "lib/io/posix_fs/posix_fs.h"

enum {
    DESIGNSTEP_FILE_BYTES = DESIGNFORM_BYTES,
    DESIGNSTEP_REPORT_BYTES = CHECKREPORT_BYTES + 1u,
    DESIGNSTEP_TEXT_BYTES = 200,
    DESIGNSTEP_PATH_BYTES = 512,
    DESIGNSTEP_NAME_BYTES = 220,
    DESIGNSTEP_PLACE_BYTES = 48,
    DESIGNSTEP_ERROR_BYTES = 320,
    DESIGNSTEP_HASH_BYTES = 3u * (DESIGNFORM_BYTES + 32u)
};

typedef enum designstep_check {
    DESIGNSTEP_CHECK_UNKNOWN = 0,
    DESIGNSTEP_CHECK_RULES,
    DESIGNSTEP_CHECK_EXAMPLES
} designstep_check;

typedef struct designstep_inputs {
    core_str_t agreed;
    core_str_t result;
    core_str_t examples;
} designstep_inputs;

typedef struct designstep_error {
    char place[DESIGNSTEP_PATH_BYTES];
    char rule[48];
    char text[DESIGNSTEP_ERROR_BYTES];
    uint32_t line;
} designstep_error;

typedef struct designstep_call {
    char *const *words;
    int count;
    const posix_fs_sys_t *sys;
    bool to_errors;
    char *out;
    size_t out_bytes;
    core_str_t text;
} designstep_call;

typedef struct designstep_state {
    designform agreed;
    designform result;
    checkreport report;
    designstep_error error;
    uint8_t agreed_hash[DESIGNFORM_HASH_BYTES];
    char agreed_raw[DESIGNSTEP_FILE_BYTES];
    char result_raw[DESIGNSTEP_FILE_BYTES];
    char examples_raw[DESIGNSTEP_FILE_BYTES];
    uint32_t agreed_len;
    uint32_t result_len;
    uint32_t examples_len;
    char hash_buf[DESIGNSTEP_HASH_BYTES];
    char find_places[CHECKREPORT_FIND_MAX][DESIGNSTEP_PLACE_BYTES];
    char find_texts[CHECKREPORT_FIND_MAX][DESIGNSTEP_TEXT_BYTES + 1u];
    char note_buf[DESIGNSTEP_TEXT_BYTES + 1u];
    bool agreed_seen[DESIGNFORM_RULES];
    bool result_seen[DESIGNFORM_RULES];
    bool example_seen[DESIGNFORM_EXAMPLES];
    char work_path[DESIGNSTEP_PATH_BYTES];
    char work_dir[DESIGNSTEP_PATH_BYTES];
    char work_leaf[DESIGNSTEP_NAME_BYTES + 1u];
    char work_temp[POSIX_FS_NAME_BUF];
} designstep_state;

void designstep_reset(designstep_state *state);
designstep_check designstep_parse_check(const char *word);
int designstep_run(designstep_check check, const designstep_inputs *inputs, designstep_state *state);
int designstep_run_folder(designstep_check check, const char *folder, designstep_state *state);
int designstep_write_out_with(const char *out_path, core_str_t data, const posix_fs_sys_t *sys, designstep_state *state);
int designstep_command(designstep_call *call, designstep_state *state);
bool designstep_write_error(const designstep_error *error, core_buf_t *into);

#endif
