#ifndef LIB_IO_GITRUN_SRC_GITRUN_PARTS_H
#define LIB_IO_GITRUN_SRC_GITRUN_PARTS_H

#include "lib/io/gitrun/gitrun.h"

void gitrun_begin(gitrun *git);
void gitrun_word(gitrun *git, gitrun_list *list, const char *first, const char *second);
void gitrun_word_span(gitrun *git, gitrun_list *list, core_str_t first, core_str_t second);
void gitrun_word_all(gitrun *git, gitrun_list *list, const core_str_t *parts, size_t count);
void gitrun_env_date(gitrun *git, const char *prefix, uint64_t seconds);
__attribute__((warn_unused_result)) gitrun_result gitrun_run(gitrun *git);
__attribute__((warn_unused_result)) gitrun_result gitrun_refuse(gitrun *git);
__attribute__((warn_unused_result)) bool gitrun_answer_id(const gitrun *git, gitrun_id *out_id);
__attribute__((warn_unused_result)) bool gitrun_hex_ok(const char *bytes, size_t count);
__attribute__((warn_unused_result)) bool gitrun_id_ok(const gitrun_id *identifier, bool allow_zero);
__attribute__((warn_unused_result)) bool gitrun_name_ok(core_str_t name);
__attribute__((warn_unused_result)) bool gitrun_path_ok(const char *path);
__attribute__((warn_unused_result)) bool gitrun_person_ok(core_str_t text);
__attribute__((warn_unused_result)) bool gitrun_message_ok(core_str_t text);

#endif
