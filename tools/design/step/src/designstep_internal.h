#ifndef TOOLS_DESIGN_STEP_SRC_DESIGNSTEP_INTERNAL_H
#define TOOLS_DESIGN_STEP_SRC_DESIGNSTEP_INTERNAL_H

#include "tools/design/step/designstep.h"

typedef struct designstep_where {
    const char *place;
    uint32_t line;
} designstep_where;

typedef struct designstep_file_slot {
    const char *name;
    char *dest;
    uint32_t *length;
} designstep_file_slot;

void designstep_set_error(designstep_error *error, designstep_where where, const char *rule, const char *text);
size_t designstep_sanitize(char *target, size_t cap, core_str_t source);
void designstep_add_find(designstep_state *state, designstep_where where, const char *rule, core_str_t text);
bool designstep_parse_number(core_str_t token, char prefix, uint32_t *number);
bool designstep_hash_inputs(designstep_state *state, designstep_check check, const designstep_inputs *inputs);
void designstep_check_from(designstep_state *state);
void designstep_check_rules(designstep_state *state);
void designstep_check_examples(designstep_state *state, core_str_t examples);
bool designstep_read_file(designstep_state *state, const char *folder, designstep_file_slot slot);
bool designstep_split_out(const char *out_path, designstep_state *state);
void designstep_drop_out_with(const char *out_path, const posix_fs_sys_t *sys, designstep_state *state);
const char *designstep_form_rule(designform_reason reason);

#endif
