#ifndef TOOLS_DESIGN_STEP_TESTS_DESIGNSTEP_KIT_H
#define TOOLS_DESIGN_STEP_TESTS_DESIGNSTEP_KIT_H

#include "tools/design/step/designstep.h"

extern designstep_state designstep_kit_state;
extern char designstep_kit_out[DESIGNSTEP_REPORT_BYTES];
extern checkreport designstep_kit_report;
extern char designstep_kit_result_buf[DESIGNSTEP_FILE_BYTES];
extern char designstep_kit_agreed_buf[DESIGNSTEP_FILE_BYTES];

core_str_t designstep_kit_agreed_design(void);
core_str_t designstep_kit_agreed_analysis(void);
core_str_t designstep_kit_agreed_no_rules(void);
core_str_t designstep_kit_make_result(core_str_t agreed, const char *rule_lines);
core_str_t designstep_kit_make_result_hash(const char *hex_hash, const char *rule_lines);
int designstep_kit_run(designstep_check check, core_str_t agreed, core_str_t result, core_str_t examples);
bool designstep_kit_encode_and_read(core_str_t *encoded);
bool designstep_kit_has_find(const char *rule, const char *needle);
bool designstep_kit_has_place_find(const char *place, const char *rule);
bool designstep_kit_make_dirs(char *in_dir, size_t in_cap, char *out_dir, size_t out_cap);
void designstep_kit_drop_dirs(const char *in_dir, const char *out_dir);
void designstep_kit_write_file(const char *dir, const char *name, core_str_t text);
void designstep_kit_drop_file(const char *dir, const char *name);
bool designstep_kit_read_file(const char *path, char *dest, size_t cap, size_t *out_len);
void designstep_kit_hex(const uint8_t hash[DESIGNFORM_HASH_BYTES], char out[65]);

#endif
