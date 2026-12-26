#include "tools/design/stub/src/designstub_internal.h"

static const char header_text[] =
    "#include <stdint.h>\n\n#include \"lib/rt/evdecl/evdecl.h\"\n#include \"$0/$1_catalog.h\"\n\n"
    "typedef struct $2_state {\n    uint32_t initialized;\n} $2_state;\n\n"
    "typedef struct $2_scratch {\n    uint32_t spare;\n} $2_scratch;\n\n"
    "extern const ev_module $2_module;\n\nconst char *$2_not_built_yet(uint16_t kind);\n\n#endif\n";

static const char buck_text[] =
    "load(\"@gate//rules:c.bzl\", \"c_library\", \"c_test\")\n\nc_library(\n    name = \"$0\",\n    srcs = glob([\"src/*.c\"]),\n"
    "    headers = [\"$0.h\"] + glob([\"src/*.h\"]),\n    exported_deps = [\n        \"//lib/rt/evdecl:evdecl\",\n"
    "        \"//$1:catalog\",\n";

static const char buck_end[] =
    "    ],\n    visibility = [\"PUBLIC\"],\n)\n\nc_test(\n    name = \"$0_test\",\n    srcs = [\"tests/$0_test.c\"],\n    deps = [\":$0\"],\n)\n";

static const char test_head[] =
    "#include <stdbool.h>\n#include <stddef.h>\n#include <stdint.h>\n\n#include \"ctest/ctest.h\"\n#include \"$0/$1.h\"\n\n";

static const char table_test[] =
    "static void t_handlers(ctest_t *test) {\n"
    "    CHECK_EQ_U64(test, $0_module.handler_count, sizeof handled / sizeof handled[0]);\n"
    "    CHECK_EQ_U64(test, $0_module.state_bytes, sizeof($0_state));\n}\n\n"
    "static void t_refusals(ctest_t *test) {\n"
    "    for (size_t index = 0; index < sizeof handled / sizeof handled[0]; index++) {\n"
    "        CHECK_EQ_U64(test, $0_module.handlers[index].kind, handled[index].kind);\n"
    "        CHECK(test, ($0_not_built_yet(handled[index].kind) != NULL) == handled[index].refused);\n    }\n"
    "    CHECK(test, $0_not_built_yet(EV_KIND_STARTED) == NULL);\n}\n\n";

static const char empty_test[] =
    "static void t_handlers(ctest_t *test) {\n    CHECK_EQ_U64(test, $0_module.handler_count, 0u);\n"
    "    CHECK_EQ_U64(test, $0_module.state_bytes, sizeof($0_state));\n}\n\n"
    "static void t_refusals(ctest_t *test) {\n    CHECK(test, $0_not_built_yet(EV_KIND_STARTED) == NULL);\n}\n\n";

static const char handler_text[] = "    (void)view;\n    (void)head;\n    (void)event;\n    (void)out;\n}\n";

static bool emit_header(designstub_state *state, const designstub_module *mod, const designstub_subsys *sub) {
    core_buf_t buf;
    designstub_begin_header(state, designstub_of_module(mod, "$0/$1.h"), &buf);
    designstub_fill(&buf, header_text, (const char *const[]){sub->folder, sub->subsys_name, mod->name});
    return designstub_finish_file(state, &buf);
}

static uint32_t refusals_of(const designstub_module *mod) {
    uint32_t count = 0u;
    for (uint32_t index = 0; index < mod->handler_count; index++) count += mod->refuses[index] ? 1u : 0u;
    return count;
}

static void put_not_built_yet(core_buf_t *buf, const designstub_state *state, const designstub_module *mod) {
    const char *const words[] = {mod->name};
    if (refusals_of(mod) == 0u) {
        designstub_fill(buf, "const char *$0_not_built_yet(uint16_t kind) {\n    (void)kind;\n    return NULL;\n}\n", words);
        return;
    }
    designstub_put_str(buf, "static const uint16_t kinds[] = {\n");
    for (uint32_t index = 0; index < mod->handler_count; index++) {
        const char *const kind[] = {state->subsystems[mod->subsys].upper_name, state->events[mod->handlers[index]].upper_name};
        if (mod->refuses[index]) designstub_fill(buf, "    $0_$1,\n", kind);
    }
    designstub_fill(buf,
                    "};\n\nconst char *$0_not_built_yet(uint16_t kind) {\n"
                    "    for (size_t index = 0; index < sizeof kinds / sizeof kinds[0]; index++) {\n"
                    "        if (kinds[index] == kind) return \"not built yet\";\n    }\n    return NULL;\n}\n",
                    words);
}

static void put_handler(core_buf_t *buf, const designstub_state *state, const designstub_module *mod, uint32_t index) {
    static const designstub_row row = {
        "\nvoid $0_on_$1(const ev_view *view, const ev_head *head, const $1 *event, ev_out *out) {\n",
        "\nvoid $0_on_$1(\n    const ev_view *view, const ev_head *head, const $1 *event, ev_out *out) {\n",
    };
    designstub_fill_row(buf, row, (const char *const[]){mod->name, state->events[mod->handlers[index]].c_name});
    designstub_put_str(buf, handler_text);
}

static bool emit_handlers(designstub_state *state, const designstub_module *mod) {
    const char *const words[] = {mod->folder, mod->name};
    core_buf_t buf;
    designstub_begin_file(state, designstub_of_module(mod, "$0/src/$1_on.c"), &buf);
    designstub_fill(&buf, "#include <stddef.h>\n\n#include \"$0/src/$1_part.h\"\n\n", words);
    put_not_built_yet(&buf, state, mod);
    for (uint32_t index = 0; index < mod->handler_count && index < DESIGNSTUB_ON_HANDLERS; index++) put_handler(&buf, state, mod, index);
    if (!designstub_finish_file(state, &buf) || mod->handler_count <= DESIGNSTUB_ON_HANDLERS) return !state->has_error;
    designstub_begin_file(state, designstub_of_module(mod, "$0/src/$1_on_more.c"), &buf);
    designstub_fill(&buf, "#include \"$0/src/$1_part.h\"\n", words);
    for (uint32_t index = DESIGNSTUB_ON_HANDLERS; index < mod->handler_count; index++) put_handler(&buf, state, mod, index);
    return designstub_finish_file(state, &buf);
}

static void put_expected(core_buf_t *buf, const designstub_state *state, const designstub_module *mod) {
    if (mod->handler_count == 0u) return;
    designstub_put_str(buf, "typedef struct expected {\n    uint16_t kind;\n    bool refused;\n} expected;\n\nstatic const expected handled[] = {\n");
    for (uint32_t index = 0; index < mod->handler_count; index++) {
        const char *kind = state->events[mod->handlers[index]].upper_name;
        const char *const words[] = {state->subsystems[mod->subsys].upper_name, kind, mod->refuses[index] ? "true" : "false"};
        designstub_fill(buf, "    {$0_$1, $2},\n", words);
    }
    designstub_put_str(buf, "};\n\n");
}

static bool emit_test(designstub_state *state, const designstub_module *mod) {
    const char *const words[] = {mod->name};
    core_buf_t buf;
    designstub_begin_file(state, designstub_of_module(mod, "$0/tests/$1_test.c"), &buf);
    designstub_fill(&buf, test_head, (const char *const[]){mod->folder, mod->name});
    put_expected(&buf, state, mod);
    designstub_fill(&buf, mod->handler_count > 0u ? table_test : empty_test, words);
    designstub_fill(&buf, "CTEST_SUITE(\"$0\", {\"handlers\", t_handlers}, {\"refusals\", t_refusals})\n", words);
    return designstub_finish_file(state, &buf);
}

static bool emit_buck(designstub_state *state, const designstub_module *mod, const designstub_subsys *sub) {
    core_buf_t buf;
    designstub_begin_file(state, designstub_of_module(mod, "$0/BUCK"), &buf);
    designstub_fill(&buf, buck_text, (const char *const[]){mod->name, sub->folder});
    for (uint32_t index = 0; index < state->library_count; index++) {
        const char *const words[] = {state->libraries[index].name};
        if (designstub_handles_library(state, mod, index)) designstub_fill(&buf, "        \"//lib/mod/$0/catalog:catalog\",\n", words);
    }
    designstub_fill(&buf, buck_end, (const char *const[]){mod->name});
    return designstub_finish_file(state, &buf);
}

static void put_design_lines(core_buf_t *buf, const designform *form, designform_word word, const char *heading) {
    const designform_line *line = designform_next(form, word, NULL);
    if (line == NULL) return;
    designstub_fill(buf, "\n## $0\n", (const char *const[]){heading});
    while (line != NULL) {
        designstub_put_str(buf, "- ");
        core_buf_put_str(buf, line->name);
        if (line->name.len > 0u) designstub_put_str(buf, ": ");
        core_buf_put_str(buf, line->text);
        core_buf_put_char(buf, '\n');
        line = designform_next(form, word, line);
    }
}

static bool emit_readme(designstub_state *state, const designstub_module *mod, core_str_t design) {
    designform_refusal why = {0};
    core_buf_t buf;
    if (!designform_read(design, &state->form_buf, &why)) return false;
    designstub_begin_file(state, designstub_of_module(mod, "$0/README.md"), &buf);
    designstub_fill(&buf, "# $0\n\nDRAFT: Empty stub module generated from design. No lock line is written.\n",
                    (const char *const[]){mod->part_name});
    put_design_lines(&buf, &state->form_buf, DESIGNFORM_GOAL, "Goal");
    put_design_lines(&buf, &state->form_buf, DESIGNFORM_LIMIT, "Limits");
    put_design_lines(&buf, &state->form_buf, DESIGNFORM_RULE, "Rules");
    return designstub_finish_file(state, &buf);
}

bool designstub_emit_module(designstub_state *state, uint32_t mod_index, const designcheck_input_file *files) {
    const designstub_module *mod = &state->modules[mod_index];
    const designstub_subsys *sub = &state->subsystems[mod->subsys];
    return emit_header(state, mod, sub) && designstub_emit_glue(state, mod_index) && emit_handlers(state, mod) &&
           emit_test(state, mod) && emit_buck(state, mod, sub) && emit_readme(state, mod, files[mod->file].text);
}
