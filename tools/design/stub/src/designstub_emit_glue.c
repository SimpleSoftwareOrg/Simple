#include "tools/design/stub/src/designstub_internal.h"

typedef void (*put_handler_fn)(core_buf_t *buf, const char *const *words);

static void put_prototype(core_buf_t *buf, const char *const *words) {
    static const designstub_row row = {
        "void $0_on_$1(const ev_view *view, const ev_head *head, const $1 *event, ev_out *out);\n",
        "void $0_on_$1(\n    const ev_view *view, const ev_head *head, const $1 *event, ev_out *out);\n",
    };
    designstub_fill_row(buf, row, words);
}

static void put_thunk(core_buf_t *buf, const char *const *words) {
    static const designstub_row row = {
        "static void $0_thunk_$1(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {\n",
        "static void $0_thunk_$1(\n    const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {\n",
    };
    designstub_fill_row(buf, row, words);
    designstub_fill(buf, "    $1 event;\n    memcpy(&event, payload, sizeof event);\n    $0_on_$1(view, head, &event, out);\n}\n\n", words);
}

static void put_handler_row(core_buf_t *buf, const char *const *words) {
    static const designstub_row row = {
        "    {.kind = $2_$3, .least = sizeof($1), .entry = &$1_entry, .handle = $0_thunk_$1},\n",
        "    {.kind = $2_$3,\n     .least = sizeof($1),\n     .entry = &$1_entry,\n     .handle = $0_thunk_$1},\n",
    };
    designstub_fill_row(buf, row, words);
}

static void each_handler(core_buf_t *buf, const designstub_state *state, const designstub_module *mod, put_handler_fn put) {
    const designstub_subsys *sub = &state->subsystems[mod->subsys];
    for (uint32_t index = 0; index < mod->handler_count; index++) {
        const designstub_event *event = &state->events[mod->handlers[index]];
        put(buf, (const char *const[]){mod->name, event->c_name, sub->upper_name, event->upper_name});
    }
}

bool designstub_handles_library(const designstub_state *state, const designstub_module *mod, uint32_t library) {
    for (uint32_t index = 0; index < mod->handler_count; index++) {
        if (state->events[mod->handlers[index]].library == library) return true;
    }
    return false;
}

designstub_target designstub_of_module(const designstub_module *mod, const char *form) {
    return (designstub_target){.form = form, .folder = mod->folder, .name = mod->name, .design = mod->file};
}

static bool emit_part(designstub_state *state, const designstub_module *mod) {
    core_buf_t buf;
    designstub_begin_header(state, designstub_of_module(mod, "$0/src/$1_part.h"), &buf);
    for (uint32_t index = 0; index < state->library_count; index++) {
        const char *const words[] = {state->libraries[index].name};
        if (designstub_handles_library(state, mod, index)) designstub_fill(&buf, "#include \"lib/mod/$0/catalog/$0_catalog.h\"\n", words);
    }
    designstub_fill(&buf, "#include \"$0/$1.h\"\n\n", (const char *const[]){mod->folder, mod->name});
    each_handler(&buf, state, mod, put_prototype);
    designstub_put_str(&buf, mod->handler_count > 0u ? "\n#endif\n" : "#endif\n");
    return designstub_finish_file(state, &buf);
}

static void put_descriptor(core_buf_t *buf, const designstub_module *mod) {
    designstub_number count = designstub_decimal(mod->handler_count);
    const char *const words[] = {mod->name, mod->part_name, count.text};
    designstub_fill(buf, "const ev_module $0_module = {\n    .name = \"$1\",\n", words);
    if (mod->handler_count > 0u) designstub_fill(buf, "    .handlers = $0_handlers,\n    .handler_count = $2,\n", words);
    designstub_fill(buf, "    .state_bytes = sizeof($0_state),\n    .scratch_bytes = sizeof($0_scratch),\n};\n", words);
}

static bool emit_glue_file(designstub_state *state, const designstub_module *mod) {
    const char *const words[] = {mod->folder, mod->name};
    core_buf_t buf;
    designstub_begin_file(state, designstub_of_module(mod, "$0/src/$1_glue.c"), &buf);
    designstub_fill(&buf, "#include <string.h>\n\n#include \"$0/src/$1_part.h\"\n\n", words);
    each_handler(&buf, state, mod, put_thunk);
    if (mod->handler_count > 0u) {
        designstub_fill(&buf, "static const ev_handler $1_handlers[] = {\n", words);
        each_handler(&buf, state, mod, put_handler_row);
        designstub_put_str(&buf, "};\n\n");
    }
    put_descriptor(&buf, mod);
    return designstub_finish_file(state, &buf);
}

bool designstub_emit_glue(designstub_state *state, uint32_t mod_index) {
    const designstub_module *mod = &state->modules[mod_index];
    return emit_part(state, mod) && emit_glue_file(state, mod);
}
