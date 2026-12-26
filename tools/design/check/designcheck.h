#ifndef TOOLS_DESIGN_CHECK_DESIGNCHECK_H
#define TOOLS_DESIGN_CHECK_DESIGNCHECK_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/ds/designfit/designfit.h"
#include "lib/ds/designpath/designpath.h"
#include "lib/fmt/designform/designform.h"
#include "lib/fmt/relplan/relplan.h"

enum {
    DESIGNCHECK_FILES = 64,
    DESIGNCHECK_FILE_BYTES = DESIGNFORM_BYTES,
    DESIGNCHECK_PATH_BYTES = 256,
    DESIGNCHECK_FINDINGS = 256,
    DESIGNCHECK_MSG_BYTES = 320,
    DESIGNCHECK_OUT_BYTES = 262144,
    DESIGNCHECK_EVENTS = 512,
    DESIGNCHECK_FIELD_NAMES = 512,
    DESIGNCHECK_EVENT_FIELDS = 2048,
    DESIGNCHECK_RULES = 512,
    DESIGNCHECK_EXAMPLES = 512,
    DESIGNCHECK_EX_EVENTS = 2048,
    DESIGNCHECK_EX_FIELDS = 8192,
    DESIGNCHECK_FIGURES = 64,
    DESIGNCHECK_RELEASE_LINES = 16,
    DESIGNCHECK_CHILDREN_MAX = DESIGNFIT_PARTS * 32,
    DESIGNCHECK_NAME_LEN = 128
};

typedef struct designcheck_input_file {
    core_str_t name;
    core_str_t text;
} designcheck_input_file;

typedef struct designcheck_options {
    const core_str_t *figures;
    uint32_t figure_count;
} designcheck_options;

typedef struct designcheck_finding {
    core_str_t file;
    uint32_t line;
    const char *rule;
    char message[DESIGNCHECK_MSG_BYTES];
} designcheck_finding;

typedef struct designcheck_summary {
    uint32_t parts;
    uint32_t events;
    uint32_t examples;
    uint32_t rules_without_example;
    uint32_t modules_without_example;
} designcheck_summary;

typedef struct designcheck_file_info {
    core_str_t filename;
    core_str_t name;
    core_str_t goal;
    core_str_t one_reason;
    uint8_t hash[DESIGNFORM_HASH_BYTES];
    uint32_t name_line;
    uint32_t one_line;
    uint32_t module_line;
    uint32_t outside_line;
    uint32_t risk_line;
    uint32_t release_count;
    uint32_t release_lines[DESIGNCHECK_RELEASE_LINES];
    core_str_t release_text[DESIGNCHECK_RELEASE_LINES];
    uint8_t kind;
    uint8_t one_answer;
    uint8_t risk;
    uint8_t outside;
    uint8_t screen;
    uint8_t skeleton;
    uint8_t has_module;
} designcheck_file_info;

typedef struct designcheck_child_ref {
    uint32_t part;
    uint32_t line;
    core_str_t child_name;
} designcheck_child_ref;

typedef struct designcheck_line_ref {
    uint32_t part;
    uint32_t event;
    uint32_t partner;
    uint32_t file_line;
    uint64_t layout;
    core_str_t partner_name;
    uint8_t way;
    bool merged;
    uint8_t reserved[2];
} designcheck_line_ref;

typedef struct designcheck_give_ref {
    uint32_t part;
    uint32_t on_event;
    uint32_t out_event;
    uint32_t line;
} designcheck_give_ref;

typedef struct designcheck_rule_info {
    uint32_t rule_id;
    uint32_t file_index;
    uint32_t line;
    core_str_t code;
    core_str_t text;
    bool has_example;
} designcheck_rule_info;

typedef struct designcheck_example_info {
    uint32_t file_index;
    uint32_t rule_index;
    uint32_t line;
    core_str_t code;
    uint32_t first_event;
    uint32_t event_count;
} designcheck_example_info;

typedef struct designcheck_draft_info {
    uint32_t part;
    uint32_t event;
    uint32_t line;
    uint64_t layout;
} designcheck_draft_info;

typedef enum designcheck_mode {
    DESIGNCHECK_PLAIN = 0,
    DESIGNCHECK_JSON,
    DESIGNCHECK_RULE_LINES,
    DESIGNCHECK_TREE,
    DESIGNCHECK_ORDER
} designcheck_mode;

typedef struct designcheck_words {
    designcheck_mode mode;
    const char *folder;
    core_str_t figures[DESIGNCHECK_FIGURES];
    uint32_t figure_count;
} designcheck_words;

typedef struct designcheck_call {
    char *const *words;
    int count;
    bool to_errors;
    char *out;
    size_t out_bytes;
    core_str_t text;
} designcheck_call;

typedef struct designcheck_scratch {
    designform form;
    designfit_room fit_room;
    designfit_report fit_report;
    designpath_room path_room;
    designpath_answer path_answer;
    designpath_gaps path_gaps;
    relplan plan;
    char release_buf[RELPLAN_BYTES];
    char work_text[DESIGNCHECK_MSG_BYTES];
    core_str_t at_file;
    uint32_t at_line;
    designcheck_words words;
    bool reached[DESIGNCHECK_EVENTS];
    char paths[DESIGNCHECK_FILES][DESIGNCHECK_PATH_BYTES];
    char names[DESIGNCHECK_FILES][DESIGNCHECK_NAME_LEN];
    char raw[DESIGNCHECK_FILES][DESIGNCHECK_FILE_BYTES];
    uint32_t raw_lengths[DESIGNCHECK_FILES];
    designcheck_input_file inputs[DESIGNCHECK_FILES];
    uint32_t depth[DESIGNFIT_PARTS];
    uint32_t order[DESIGNFIT_PARTS];
    bool placed[DESIGNFIT_PARTS];
    uint32_t field_offsets[DESIGNFORM_FIELDS];
    core_str_t draft_pairs[DESIGNFORM_FIELDS];
    uint32_t sort_order[DESIGNCHECK_FILES];
    char hash_text[DESIGNCHECK_FILES * (DESIGNCHECK_NAME_LEN + DESIGNFORM_HASH_BYTES * 2 + 4)];
} designcheck_scratch;

typedef struct designcheck_state {
    uint32_t file_count;
    uint32_t part_count;
    uint32_t line_count;
    uint32_t fit_line_count;
    uint32_t give_count;
    uint32_t child_count;
    uint32_t draft_count;
    uint32_t event_count;
    uint32_t field_name_count;
    uint32_t event_field_count;
    uint32_t rule_count;
    uint32_t example_count;
    uint32_t ex_event_count;
    uint32_t ex_field_count;
    uint32_t finding_count;
    uint32_t fit_cut;
    uint32_t error_count;
    uint32_t one_no_file;
    uint32_t tree_order_count;
    uint32_t early_part;
    uint32_t max_depth;
    bool has_one_no;
    bool has_cycle;
    bool has_tree_order;
    uint8_t tree_hash[DESIGNFORM_HASH_BYTES];
    uint32_t part_depth[DESIGNFIT_PARTS];
    uint32_t tree_order[DESIGNFIT_PARTS];
    designcheck_summary summary;
    designcheck_file_info files[DESIGNCHECK_FILES];
    uint32_t part_files[DESIGNFIT_PARTS];
    designfit_part parts[DESIGNFIT_PARTS];
    uint32_t parent_refs[DESIGNFIT_PARTS];
    bool last_level[DESIGNFIT_PARTS];
    designfit_line lines[DESIGNFIT_LINES];
    designfit_give gives[DESIGNFIT_LINES];
    designcheck_line_ref line_refs[DESIGNFIT_LINES];
    designcheck_give_ref give_refs[DESIGNFIT_LINES];
    designcheck_child_ref child_refs[DESIGNCHECK_CHILDREN_MAX];
    designcheck_draft_info drafts[DESIGNFIT_LINES];
    core_str_t events[DESIGNCHECK_EVENTS];
    core_str_t field_names[DESIGNCHECK_FIELD_NAMES];
    designpath_field event_fields[DESIGNCHECK_EVENT_FIELDS];
    designcheck_rule_info rules[DESIGNCHECK_RULES];
    uint32_t rule_ids[DESIGNCHECK_RULES];
    designcheck_example_info examples[DESIGNCHECK_EXAMPLES];
    designpath_example path_examples[DESIGNCHECK_EXAMPLES];
    designpath_event ex_events[DESIGNCHECK_EX_EVENTS];
    uint32_t ex_fields[DESIGNCHECK_EX_FIELDS];
    designcheck_finding findings[DESIGNCHECK_FINDINGS];
    designcheck_finding error;
    char error_file[DESIGNCHECK_PATH_BYTES];
    designcheck_scratch scratch;
} designcheck_state;

void designcheck_reset(designcheck_state *state);
int designcheck_run(const designcheck_input_file *files, uint32_t file_count, const designcheck_options *options, designcheck_state *state);
int designcheck_run_folder(const char *folder, const designcheck_options *options, designcheck_state *state);
int designcheck_command(designcheck_call *call, designcheck_state *state);
uint32_t designcheck_not_shown(const designcheck_state *state);

bool designcheck_write_plain(const designcheck_state *state, core_buf_t *into);
bool designcheck_write_json(const designcheck_state *state, core_buf_t *into);
bool designcheck_write_rules(const designcheck_state *state, core_buf_t *into);
bool designcheck_write_tree(const designcheck_state *state, core_buf_t *into);
bool designcheck_write_tree_error(const designcheck_state *state, bool for_tree, core_buf_t *into);
bool designcheck_write_order(const designcheck_state *state, core_buf_t *into);
bool designcheck_write_error(const designcheck_state *state, core_buf_t *into);
void designcheck_put_safe(core_buf_t *into, core_str_t text);

#endif
