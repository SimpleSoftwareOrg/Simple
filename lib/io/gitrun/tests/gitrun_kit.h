#ifndef LIB_IO_GITRUN_TESTS_GITRUN_KIT_H
#define LIB_IO_GITRUN_TESTS_GITRUN_KIT_H

#include "lib/io/gitrun/gitrun.h"

enum { GITRUN_KIT_PATH = 512, GITRUN_KIT_FILE_MOST = 163840 };

typedef struct gitrun_kit {
    char base[GITRUN_KIT_PATH];
    char program[GITRUN_KIT_PATH];
    char home[GITRUN_KIT_PATH];
    char work[GITRUN_KIT_PATH];
    char file[GITRUN_KIT_PATH];
    gitrun_id first;
    gitrun_id second;
    gitrun_id third;
    gitrun_id zero;
} gitrun_kit;

__attribute__((warn_unused_result)) bool gitrun_kit_setup(gitrun_kit *kit, gitrun *git, uint32_t time_ms, size_t output_bytes);
__attribute__((warn_unused_result)) bool gitrun_kit_script(const gitrun_kit *kit, const char *body);
__attribute__((warn_unused_result)) bool gitrun_kit_folder(const gitrun_kit *kit, const char *name, char *out_path, size_t capacity);
__attribute__((warn_unused_result)) bool gitrun_kit_write_file(const char *path, const char *bytes, size_t length);
__attribute__((warn_unused_result)) size_t gitrun_kit_read_file(const char *path, char *buffer, size_t capacity);
__attribute__((warn_unused_result)) bool gitrun_kit_exists(const char *path);
__attribute__((warn_unused_result)) bool gitrun_kit_id_zero(const gitrun_id *identifier);
__attribute__((warn_unused_result)) bool gitrun_kit_joined_zero(const gitrun_joined *joined);
__attribute__((warn_unused_result)) bool gitrun_kit_path_of(const gitrun_kit *kit, const char *name, char *out_path, size_t capacity);
void gitrun_kit_fill_id(gitrun_id *identifier, char digit);
typedef struct gitrun_kit_buf {
    char *data;
    size_t capacity;
    size_t used;
} gitrun_kit_buf;

__attribute__((warn_unused_result)) bool gitrun_kit_append_line(gitrun_kit_buf *target, const char *line);
__attribute__((warn_unused_result)) bool gitrun_kit_append_pair(gitrun_kit_buf *target, const char *first, const char *second);
void gitrun_kit_add_common_words(gitrun_kit_buf *target);
__attribute__((warn_unused_result)) bool gitrun_kit_env_common_ok(const char *text, size_t length, const char *home);

#endif
