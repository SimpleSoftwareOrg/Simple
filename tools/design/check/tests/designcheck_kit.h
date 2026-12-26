#ifndef TOOLS_DESIGN_CHECK_TESTS_DESIGNCHECK_KIT_H
#define TOOLS_DESIGN_CHECK_TESTS_DESIGNCHECK_KIT_H

#include "tools/design/check/designcheck.h"

typedef struct designcheck_edit_buf {
    char *data;
    size_t cap;
} designcheck_edit_buf;

extern designcheck_state designcheck_kit_state;
extern char designcheck_kit_out[131072];
extern core_buf_t designcheck_kit_buf;

int designcheck_kit_run(const designcheck_input_file *files, uint32_t count);
int designcheck_kit_run_with(const designcheck_input_file *files, uint32_t count, const designcheck_options *options);
bool designcheck_kit_has_finding(const char *file, uint32_t line, const char *rule);
bool designcheck_kit_has_rule(const char *rule);
uint32_t designcheck_kit_count_rule(const char *rule);
const char *designcheck_kit_message(const char *file, uint32_t line, const char *rule);
void designcheck_kit_fresh_buf(void);
bool designcheck_kit_contains(const char *needle);
bool designcheck_kit_make_dir(void);
void designcheck_kit_drop_dir(void);
const char *designcheck_kit_dir(void);
void designcheck_kit_write(const char *name, core_str_t text);
void designcheck_kit_drop(const char *name);
core_str_t designcheck_kit_root_design(void);
core_str_t designcheck_kit_mid_design(void);
core_str_t designcheck_kit_leaf_design(void);
core_str_t designcheck_kit_analysis(void);
core_str_t designcheck_kit_replace(designcheck_edit_buf target, core_str_t source, const char *old_text, const char *new_text);

#endif
