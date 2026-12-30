#ifndef TOOLS_DESIGN_CHECK_SRC_DESIGNCHECK_INTERNAL_H
#define TOOLS_DESIGN_CHECK_SRC_DESIGNCHECK_INTERNAL_H

#include "tools/design/check/designcheck.h"

typedef struct designcheck_place {
    core_str_t file;
    uint32_t line;
} designcheck_place;

typedef struct designcheck_said {
    const char *rule;
    const char *text;
} designcheck_said;

typedef enum designcheck_table {
    DESIGNCHECK_TABLE_EVENTS = 0,
    DESIGNCHECK_TABLE_FIELD_NAMES,
    DESIGNCHECK_TABLE_EVENT_FIELDS,
    DESIGNCHECK_TABLE_LINES,
    DESIGNCHECK_TABLE_GIVES,
    DESIGNCHECK_TABLE_DRAFTS,
    DESIGNCHECK_TABLE_CHILDREN,
    DESIGNCHECK_TABLE_RULES,
    DESIGNCHECK_TABLE_EXAMPLES,
    DESIGNCHECK_TABLE_EX_EVENTS,
    DESIGNCHECK_TABLE_EX_FIELDS
} designcheck_table;

void designcheck_put_hex(core_buf_t *into, const uint8_t hash[DESIGNFORM_HASH_BYTES]);
void designcheck_put_json_str(core_buf_t *into, core_str_t text);
void designcheck_set_error(designcheck_state *state, designcheck_place where, const char *rule, core_str_t message);
void designcheck_add_finding(designcheck_state *state, designcheck_place where, const char *rule, core_str_t message);
void designcheck_add_finding_text(designcheck_state *state, designcheck_place where, const char *rule, const char *message);
designcheck_said designcheck_say_form(designform_reason reason);
designcheck_said designcheck_say_plan(relplan_reason reason);
designcheck_said designcheck_say_fit(designfit_rule rule);
uint32_t designcheck_u32(size_t value);
bool designcheck_has_room(designcheck_state *state, designcheck_table table, uint32_t count);

bool designcheck_intern_event(designcheck_state *state, core_str_t name, uint32_t *out_id);
bool designcheck_intern_field(designcheck_state *state, core_str_t name, uint32_t *out_id);
bool designcheck_add_event_field(designcheck_state *state, uint32_t event_id, uint32_t field_id);
uint32_t designcheck_find_part(const designcheck_state *state, core_str_t name);
uint64_t designcheck_layout_hash(designcheck_state *state, core_str_t types);

bool designcheck_handle_design_line(designcheck_state *state, uint32_t part, const designform_line *line);
bool designcheck_add_rule(designcheck_state *state, uint32_t file_index, const designform_line *line);
bool designcheck_extract_meta(designcheck_file_info *info, const designform_line *line);
bool designcheck_extract_examples(designcheck_state *state, uint32_t file_index);
bool designcheck_extract_lines(designcheck_state *state, uint32_t file_index, uint32_t part);
bool designcheck_load_all(const designcheck_input_file *files, uint32_t file_count, designcheck_state *state);
void designcheck_resolve_tree(designcheck_state *state);
void designcheck_check_plans(designcheck_state *state, const designcheck_options *options);
void designcheck_run_checks(designcheck_state *state);
void designcheck_compute_tree_order(designcheck_state *state);
void designcheck_check_fit(designcheck_state *state, const designfit_tree *tree);
const designcheck_line_ref *designcheck_find_row(const designcheck_state *state, const designfit_finding *finding, uint32_t before);
designcheck_place designcheck_place_of(designcheck_state *state, const designfit_finding *finding, const designcheck_line_ref *row);

#endif
