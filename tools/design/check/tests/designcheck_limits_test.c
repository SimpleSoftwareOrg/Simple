#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/design/check/tests/designcheck_kit.h"

enum { MOST_FILES = 17, SHARED = 999, TREE_WIDTH = 32, TREE_GOAL = 840 };

typedef struct limits_shape {
    uint32_t ins;
    uint32_t ons;
    uint32_t gives;
    uint32_t drafts;
    uint32_t fields;
    uint32_t rules;
    uint32_t examples;
    uint32_t events;
    uint32_t values;
    bool fresh_events;
    bool fresh_fields;
} limits_shape;

typedef struct limits_case {
    limits_shape full;
    limits_shape extra;
    uint32_t files;
    uint32_t line;
    const char *text;
} limits_case;

static char file_texts[MOST_FILES][DESIGNCHECK_FILE_BYTES + 1];
static char file_names[MOST_FILES][32];
static designcheck_input_file files[MOST_FILES];
static designform read_tree;
static char tree_text[4096];
static designcheck_call call;

static void put_numbered(core_buf_t *into, const char *before, uint32_t number, const char *after) {
    core_buf_put_str(into, core_str_from_cstr(before));
    core_buf_put_u64(into, number);
    core_buf_put_str(into, core_str_from_cstr(after));
}

static void put_fields(core_buf_t *into, uint32_t first, uint32_t count, const char *value) {
    for (uint32_t field = 0; field < count; field++) put_numbered(into, " f", first + field, value);
    core_buf_put_char(into, '\n');
}

static void put_event_lines(core_buf_t *into, const limits_shape *shape, uint32_t file) {
    uint32_t group = shape->fresh_events ? file : SHARED;
    for (uint32_t index = 0; index < shape->ins; index++) {
        put_numbered(into, "in g", group, "");
        put_numbered(into, ".e", index, " from world\n");
    }
    for (uint32_t index = 0; index < shape->ons; index++) {
        put_numbered(into, "on a.e", index, " gives b.e0");
        for (uint32_t give = 1; give < shape->gives; give++) put_numbered(into, ", b.e", give, "");
        core_buf_put_char(into, '\n');
    }
    for (uint32_t index = 0; index < shape->drafts; index++) {
        put_numbered(into, "event d.e", index, " draft");
        put_fields(into, shape->fresh_fields ? index * shape->fields : 0u, shape->fields, ":u8");
    }
}

static void put_examples(core_buf_t *into, const limits_shape *shape) {
    for (uint32_t index = 1; index <= shape->rules; index++) put_numbered(into, "rule R", index, " One rule.\n");
    for (uint32_t index = 1; index <= shape->examples; index++) {
        put_numbered(into, "example X", index, " for R1\nwhen d.e0");
        put_fields(into, 0u, shape->values, "=1");
        for (uint32_t event = 1; event < shape->events; event++) {
            core_buf_put_str(into, core_str_from_cstr("then d.e0"));
            put_fields(into, 0u, shape->values, "=1");
        }
    }
}

static void write_file(ctest_t *test, const limits_shape *shape, uint32_t file) {
    core_buf_t into;
    (void)snprintf(file_names[file], sizeof file_names[file], "p%02u.design", file);
    CHECK(test, core_buf_init(&into, file_texts[file], sizeof file_texts[file]));
    put_numbered(&into, "form 1\nkind design\nname p", file, "\ngoal One part.\none person yes\n");
    put_numbered(&into, "module systems/p", file, "\nrisk low ok\n");
    put_event_lines(&into, shape, file);
    put_examples(&into, shape);
    CHECK(test, !core_buf_overflow(&into));
    files[file] = (designcheck_input_file){core_str_from_cstr(file_names[file]), core_buf_str(&into)};
}

static void check_limit(ctest_t *test, const limits_case *row) {
    for (uint32_t file = 0; file < row->files; file++) write_file(test, &row->full, file);
    CHECK(test, designcheck_kit_run(files, row->files) < 2);
    CHECK_EQ_U64(test, designcheck_kit_state.error_count, 0u);
    write_file(test, &row->extra, row->files);
    CHECK_EQ_U64(test, (uint64_t)designcheck_kit_run(files, row->files + 1u), 2u);
    CHECK_EQ_STR(test, designcheck_kit_state.error.rule, "too_many");
    CHECK_EQ_STR(test, designcheck_kit_state.error.message, row->text);
    CHECK_EQ_U64(test, designcheck_kit_state.error.line, row->line);
    CHECK_EQ_STR(test, designcheck_kit_state.error_file, file_names[row->files]);
}

static void t_design_lines_above_a_limit_name_their_line(ctest_t *test) {
    static const limits_case rows[] = {
        {{.ins = 64}, {.ins = 1}, 16u, 8u, "this line does not fit, the folder has more than 1024 in and out lines"},
        {{.ons = 64, .gives = 16}, {.ons = 1, .gives = 1}, 1u, 8u,
         "this line does not fit, the folder has more than 1024 events behind gives in on lines"},
        {{.drafts = 128, .fields = 1}, {.ins = 1, .drafts = 1, .fields = 1}, 8u, 9u,
         "this line does not fit, the folder has more than 1024 event lines"},
        {{.ins = 64, .fresh_events = true}, {.drafts = 1, .fields = 1}, 8u, 8u,
         "this line does not fit, the folder has more than 512 different event names"},
    };
    for (size_t index = 0; index < sizeof rows / sizeof rows[0]; index++) check_limit(test, &rows[index]);
}

static void t_fields_above_a_limit_name_their_line(ctest_t *test) {
    static const limits_case rows[] = {
        {{.drafts = 16, .fields = 32, .fresh_fields = true}, {.drafts = 17, .fields = 31, .fresh_fields = true}, 1u, 24u,
         "this line does not fit, the folder has more than 512 different field names"},
        {{.drafts = 64, .fields = 32}, {.drafts = 65, .fields = 1}, 1u, 72u,
         "this line does not fit, the folder has more than 2048 pairs of an event and a field in event lines"},
    };
    for (size_t index = 0; index < sizeof rows / sizeof rows[0]; index++) check_limit(test, &rows[index]);
}

static void t_examples_above_a_limit_name_their_line(ctest_t *test) {
    static const limits_case rows[] = {
        {{.rules = 64}, {.ins = 2, .rules = 1}, 8u, 10u, "this line does not fit, the folder has more than 512 rules"},
        {{.rules = 1, .examples = 32, .events = 2, .values = 1}, {.rules = 1, .examples = 1, .events = 2, .values = 1}, 16u, 9u,
         "this line does not fit, the folder has more than 512 examples"},
        {{.rules = 1, .examples = 32, .events = 16, .values = 1}, {.rules = 1, .examples = 1, .events = 2, .values = 1}, 4u, 10u,
         "this line does not fit, the folder has more than 2048 events in examples"},
        {{.rules = 1, .examples = 16, .events = 16, .values = 32}, {.rules = 1, .examples = 1, .events = 2, .values = 1}, 1u, 10u,
         "this line does not fit, the folder has more than 8192 fields in examples"},
    };
    for (size_t index = 0; index < sizeof rows / sizeof rows[0]; index++) check_limit(test, &rows[index]);
}

static void put_children(core_buf_t *into, uint32_t part) {
    uint32_t first = part * TREE_WIDTH + 1u;
    if (part > 1u) {
        put_numbered(into, "module systems/p", part, "\n");
        return;
    }
    for (uint32_t child = first; child < first + TREE_WIDTH && child < DESIGNCHECK_FILES; child++) put_numbered(into, "child p", child, "\n");
}

static void write_tree_part(ctest_t *test, uint32_t part, size_t goal_bytes) {
    core_buf_t into;
    char name[32];
    (void)snprintf(name, sizeof name, "p%02u.design", part);
    CHECK(test, core_buf_init(&into, tree_text, sizeof tree_text));
    put_numbered(&into, "form 1\nkind design\nname p", part, "\ngoal ");
    for (size_t index = 0; index < goal_bytes; index++) core_buf_put_char(&into, 'g');
    core_buf_put_str(&into, core_str_from_cstr("\none person yes\nin a.go from "));
    if (part == 0u) core_buf_put_str(&into, core_str_from_cstr("world\n"));
    else put_numbered(&into, "p", (part - 1u) / TREE_WIDTH, "\n");
    put_children(&into, part);
    core_buf_put_str(&into, core_str_from_cstr("risk low ok\n"));
    CHECK(test, !core_buf_overflow(&into));
    designcheck_kit_write(name, core_buf_str(&into));
}

static int run_tree(void) {
    static char program[] = "designcheck";
    static char flag[] = "--tree";
    static char folder[256];
    static char *words[] = {program, flag, folder};
    (void)snprintf(folder, sizeof folder, "%s", designcheck_kit_dir());
    call = (designcheck_call){.words = words, .count = 3, .out = designcheck_kit_out, .out_bytes = sizeof designcheck_kit_out};
    return designcheck_command(&call, &designcheck_kit_state);
}

static void drop_tree(void) {
    char name[32];
    for (uint32_t part = 0; part < DESIGNCHECK_FILES; part++) {
        (void)snprintf(name, sizeof name, "p%02u.design", part);
        designcheck_kit_drop(name);
    }
    designcheck_kit_drop_dir();
}

static void t_a_tree_is_never_larger_than_designform_reads(ctest_t *test) {
    designform_refusal why = {0};
    CHECK(test, designcheck_kit_make_dir());
    for (uint32_t part = 0; part < DESIGNCHECK_FILES; part++) write_tree_part(test, part, TREE_GOAL);
    CHECK_EQ_U64(test, (uint64_t)run_tree(), 0u);
    CHECK(test, call.text.len < DESIGNFORM_BYTES);
    size_t missing = DESIGNFORM_BYTES - call.text.len;
    write_tree_part(test, DESIGNCHECK_FILES - 1u, TREE_GOAL + missing);
    CHECK_EQ_U64(test, (uint64_t)run_tree(), 0u);
    CHECK_EQ_U64(test, call.text.len, DESIGNFORM_BYTES);
    CHECK(test, designform_read(call.text, &read_tree, &why));
    write_tree_part(test, DESIGNCHECK_FILES - 1u, TREE_GOAL + missing + 1u);
    CHECK_EQ_U64(test, (uint64_t)run_tree(), 2u);
    CHECK(test, call.to_errors);
    CHECK(test, core_str_find(call.text, core_str_from_cstr("designcheck: output_too_large: ")) == 0u);
    designcheck_kit_fresh_buf();
    CHECK(test, !designcheck_write_tree(&designcheck_kit_state, &designcheck_kit_buf));
    CHECK_EQ_U64(test, core_buf_len(&designcheck_kit_buf), 0u);
    drop_tree();
}

CTEST_SUITE("designcheck_limits",
            {"design_lines_above_a_limit_name_their_line", t_design_lines_above_a_limit_name_their_line},
            {"fields_above_a_limit_name_their_line", t_fields_above_a_limit_name_their_line},
            {"examples_above_a_limit_name_their_line", t_examples_above_a_limit_name_their_line},
            {"a_tree_is_never_larger_than_designform_reads", t_a_tree_is_never_larger_than_designform_reads})
