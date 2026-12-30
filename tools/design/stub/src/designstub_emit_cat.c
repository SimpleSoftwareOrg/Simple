#include "tools/design/stub/src/designstub_internal.h"

static designstub_number signed_text(int64_t value) {
    designstub_number number = {{0}};
    core_buf_t buf;
    if (value >= 0) return designstub_decimal((uint64_t)value);
    (void)core_buf_init(&buf, number.text, sizeof number.text);
    if (value == INT64_MIN) {
        designstub_put_str(&buf, "INT64_MIN");
        return number;
    }
    core_buf_put_char(&buf, '-');
    core_buf_put_u64(&buf, (uint64_t)-value);
    return number;
}

static void put_struct(core_buf_t *buf, const designstub_state *state, const designstub_event *event) {
    designstub_fill(buf, "typedef struct $0 {\n", (const char *const[]){event->c_name});
    for (uint32_t index = 0; index < event->field_count; index++) {
        const designstub_field *field = &state->fields[event->first_field + index];
        designstub_number count = designstub_decimal(field->count);
        const char *const words[] = {designstub_scalar_ctype(field->scalar), field->name, count.text};
        designstub_fill(buf, field->count > 1u ? "    $0 $1[$2];\n" : "    $0 $1;\n", words);
    }
    designstub_fill(buf, "} $0;\n\n", (const char *const[]){event->c_name});
}

static void put_size_checks(core_buf_t *buf, const designstub_state *state, const designstub_event *event) {
    designstub_number bytes = designstub_decimal(event->fixed_bytes);
    designstub_fill(buf, "_Static_assert(sizeof($0) == $1, \"$2\");\n", (const char *const[]){event->c_name, bytes.text, event->name});
    for (uint32_t index = 0; index < event->field_count; index++) {
        const designstub_field *field = &state->fields[event->first_field + index];
        designstub_number offset = designstub_decimal(field->offset);
        const char *const words[] = {event->c_name, field->name, offset.text};
        designstub_fill(buf, "_Static_assert(offsetof($0, $1) == $2, \"offset\");\n", words);
    }
    core_buf_put_char(buf, '\n');
}

static void put_range(core_buf_t *buf, const designstub_field *field) {
    designstub_number low = signed_text(field->low);
    designstub_number high = signed_text(field->high);
    if (field->bounded) designstub_fill(buf, ",\n     .bounded = true, .low = $0, .high = $1", (const char *const[]){low.text, high.text});
    designstub_put_str(buf, "},\n");
}

static void put_field_row(core_buf_t *buf, const designstub_event *event, const designstub_field *field) {
    static const designstub_row row = {
        "    {.name = \"$0\", .scalar = $1, .role = $2, .offset = offsetof($3, $0), .count = $4",
        "    {.name = \"$0\", .scalar = $1, .role = $2,\n     .offset = offsetof($3, $0), .count = $4",
    };
    designstub_number count = designstub_decimal(field->count);
    const char *role = field->role == EV_RESERVED ? "EV_RESERVED" : "EV_PLAIN";
    const char *const words[] = {field->name, designstub_scalar_enum(field->scalar), role, event->c_name, count.text};
    designstub_fill_row(buf, row, words);
    put_range(buf, field);
}

static void put_entry(core_buf_t *buf, const designstub_state *state, const designstub_event *event) {
    designstub_number count = designstub_decimal(event->field_count);
    const char *const words[] = {event->c_name, event->name, count.text};
    designstub_fill(buf, "static const ev_field $0_fields[] = {\n", words);
    for (uint32_t index = 0; index < event->field_count; index++) {
        put_field_row(buf, event, &state->fields[event->first_field + index]);
    }
    designstub_fill(buf,
                    "};\n\nconst ev_entry $0_entry = {\n    .name = \"$1\",\n    .border = EV_EXTERNAL,\n    .use = EV_CONSUMED,\n"
                    "    .fixed_bytes = sizeof($0),\n    .fields = $0_fields,\n    .field_count = $2,\n};\n\n",
                    words);
}

typedef void (*put_event_fn)(core_buf_t *buf, const designstub_state *state, const designstub_event *event);

static void put_extern(core_buf_t *buf, const designstub_state *state, const designstub_event *event) {
    (void)state;
    designstub_fill(buf, "extern const ev_entry $0_entry;\n", (const char *const[]){event->c_name});
}

static void put_pointer(core_buf_t *buf, const designstub_state *state, const designstub_event *event) {
    (void)state;
    designstub_fill(buf, "    &$0_entry,\n", (const char *const[]){event->c_name});
}

static void put_listed(core_buf_t *buf, const designstub_state *state, const designstub_event *event) {
    designstub_number bytes = designstub_decimal(event->fixed_bytes);
    (void)state;
    designstub_fill(buf, "- $0 ($1 bytes)\n", (const char *const[]){event->name, bytes.text});
}

static void each_of_library(core_buf_t *buf, const designstub_state *state, uint32_t library, put_event_fn put) {
    for (uint32_t index = 0; index < state->event_count; index++) {
        if (state->events[index].used && state->events[index].library == library) put(buf, state, &state->events[index]);
    }
}

static void each_of_subsystem(core_buf_t *buf, const designstub_state *state, const designstub_subsys *sub, put_event_fn put) {
    for (uint32_t index = 0; index < state->event_count; index++) {
        if (sub->uses[index]) put(buf, state, &state->events[index]);
    }
}

static void each_own(core_buf_t *buf, const designstub_state *state, const designstub_subsys *sub, put_event_fn put) {
    for (uint32_t index = 0; index < state->event_count; index++) {
        if (sub->uses[index] && state->events[index].library == DESIGNSTUB_NONE) put(buf, state, &state->events[index]);
    }
}

static bool uses_library(const designstub_state *state, const designstub_subsys *sub, uint32_t library) {
    for (uint32_t index = 0; index < state->event_count; index++) {
        if (sub->uses[index] && state->events[index].library == library) return true;
    }
    return false;
}

static uint32_t libraries_of(const designstub_state *state, const designstub_subsys *sub) {
    uint32_t count = 0u;
    for (uint32_t index = 0; index < state->library_count; index++) count += uses_library(state, sub, index) ? 1u : 0u;
    return count;
}

static void each_library(core_buf_t *buf, const designstub_state *state, const designstub_subsys *sub, const char *form) {
    for (uint32_t index = 0; index < state->library_count; index++) {
        if (uses_library(state, sub, index)) designstub_fill(buf, form, (const char *const[]){state->libraries[index].name});
    }
}

static const char catalog_includes[] =
    "#include <stddef.h>\n#include <stdint.h>\n\n#include \"lib/rt/evdecl/evdecl.h\"\n\n";
static const char catalog_readme[] =
    "# $0 draft catalog\n\nDRAFT: This catalog is generated from a design and is not permanent. No lock line is written.\n\nDraft events:\n";
static const char catalog_buck[] =
    "load(\"@gate//rules:c.bzl\", \"c_library\")\n\nc_library(\n    name = \"catalog\",\n    srcs = [\"$0_catalog.c\"],\n"
    "    headers = [\"$0_catalog.h\"],\n    exported_deps = [\n        \"//lib/rt/evdecl:evdecl\",\n";
static const char catalog_buck_end[] = "    ],\n    visibility = [\"PUBLIC\"],\n)\n";

static designstub_target of_library(const designstub_library *library, const char *form, uint32_t design) {
    return (designstub_target){.form = form, .name = library->name, .design = design};
}

static designstub_target of_subsystem(const designstub_subsys *sub, const char *form) {
    return (designstub_target){.form = form, .folder = sub->folder, .name = sub->subsys_name, .design = sub->file};
}

static bool emit_library_header(designstub_state *state, uint32_t library_index, uint32_t design) {
    const designstub_library *library = &state->libraries[library_index];
    core_buf_t buf;
    designstub_begin_header(state, of_library(library, "lib/mod/$1/catalog/$1_catalog.h", design), &buf);
    designstub_put_str(&buf, catalog_includes);
    each_of_library(&buf, state, library_index, put_struct);
    each_of_library(&buf, state, library_index, put_size_checks);
    each_of_library(&buf, state, library_index, put_extern);
    designstub_fill(&buf, "extern const ev_catalog $0_library;\n\n#endif\n", (const char *const[]){library->name});
    return designstub_finish_file(state, &buf);
}

static bool emit_library_source(designstub_state *state, uint32_t library_index, uint32_t design) {
    const designstub_library *library = &state->libraries[library_index];
    designstub_number count = designstub_decimal(library->event_count);
    const char *const words[] = {library->name, count.text};
    core_buf_t buf;
    designstub_begin_file(state, of_library(library, "lib/mod/$1/catalog/$1_catalog.c", design), &buf);
    designstub_fill(&buf, "#include \"lib/mod/$0/catalog/$0_catalog.h\"\n\n", words);
    each_of_library(&buf, state, library_index, put_entry);
    designstub_fill(&buf, "static const ev_entry *const $0_entries[] = {\n", words);
    each_of_library(&buf, state, library_index, put_pointer);
    designstub_fill(&buf,
                    "};\n\nconst ev_catalog $0_library = {\n    .name = \"$0\",\n    .scope = EV_SCOPE_LIBRARY,\n"
                    "    .entries = $0_entries,\n    .entry_count = $1,\n};\n",
                    words);
    return designstub_finish_file(state, &buf);
}

static bool emit_library_texts(designstub_state *state, uint32_t library_index, uint32_t design) {
    const designstub_library *library = &state->libraries[library_index];
    const char *const words[] = {library->name};
    core_buf_t buf;
    designstub_begin_file(state, of_library(library, "lib/mod/$1/catalog/BUCK", design), &buf);
    designstub_fill(&buf, catalog_buck, words);
    designstub_put_str(&buf, catalog_buck_end);
    if (!designstub_finish_file(state, &buf)) return false;
    designstub_begin_file(state, of_library(library, "lib/mod/$1/catalog/README.md", design), &buf);
    designstub_fill(&buf, catalog_readme, words);
    each_of_library(&buf, state, library_index, put_listed);
    return designstub_finish_file(state, &buf);
}

bool designstub_emit_library(designstub_state *state, uint32_t library_index) {
    uint32_t design = state->events[state->libraries[library_index].first_event].file;
    return emit_library_header(state, library_index, design) && emit_library_source(state, library_index, design) &&
           emit_library_texts(state, library_index, design);
}

static void put_kinds(core_buf_t *buf, const designstub_state *state, const designstub_subsys *sub, uint32_t scope) {
    static const designstub_row row = {
        ",\n    $0_$1 = $0_SCOPE * EV_SCOPE_KINDS + $2",
        ",\n    $0_$1 =\n        $0_SCOPE * EV_SCOPE_KINDS + $2",
    };
    designstub_number number = designstub_decimal(scope);
    uint32_t place = 0u;
    designstub_fill(buf, "enum {\n    $0_SCOPE = $1", (const char *const[]){sub->upper_name, number.text});
    for (uint32_t index = 0; index < state->event_count; index++) {
        if (!sub->uses[index]) continue;
        number = designstub_decimal(place++);
        designstub_fill_row(buf, row, (const char *const[]){sub->upper_name, state->events[index].upper_name, number.text});
    }
    designstub_put_str(buf, "\n};\n\n");
}

static bool emit_subsystem_header(designstub_state *state, uint32_t subsys_index) {
    const designstub_subsys *sub = &state->subsystems[subsys_index];
    core_buf_t buf;
    designstub_begin_header(state, of_subsystem(sub, "$0/$1_catalog.h"), &buf);
    designstub_put_str(&buf, catalog_includes);
    each_own(&buf, state, sub, put_struct);
    each_own(&buf, state, sub, put_size_checks);
    put_kinds(&buf, state, sub, EV_SCOPE_FIRST_SUBSYSTEM + subsys_index);
    each_own(&buf, state, sub, put_extern);
    designstub_fill(&buf, "extern const ev_catalog $0_catalog;\n\n#endif\n", (const char *const[]){sub->c_name});
    return designstub_finish_file(state, &buf);
}

static void put_subsystem_catalog(core_buf_t *buf, const designstub_state *state, const designstub_subsys *sub) {
    designstub_number count = designstub_decimal(sub->event_count);
    designstub_number libraries = designstub_decimal(libraries_of(state, sub));
    const char *const words[] = {sub->c_name, sub->name, sub->upper_name, count.text, libraries.text};
    bool has_library = libraries_of(state, sub) > 0u;
    if (has_library) {
        designstub_fill(buf, "static const ev_catalog *const $0_libraries[] = {\n", words);
        each_library(buf, state, sub, "    &$0_library,\n");
        designstub_put_str(buf, "};\n\n");
    }
    designstub_fill(buf,
                    "const ev_catalog $0_catalog = {\n    .name = \"$1\",\n    .scope = $2_SCOPE,\n    .entries = $0_entries,\n"
                    "    .entry_count = $3,\n",
                    words);
    if (has_library) designstub_fill(buf, "    .libraries = $0_libraries,\n    .library_count = $4,\n", words);
    designstub_put_str(buf, "};\n");
}

static bool emit_subsystem_source(designstub_state *state, const designstub_subsys *sub) {
    core_buf_t buf;
    designstub_begin_file(state, of_subsystem(sub, "$0/$1_catalog.c"), &buf);
    designstub_fill(&buf, "#include \"$0/$1_catalog.h\"\n\n", (const char *const[]){sub->folder, sub->subsys_name});
    each_library(&buf, state, sub, "#include \"lib/mod/$0/catalog/$0_catalog.h\"\n");
    if (libraries_of(state, sub) > 0u) core_buf_put_char(&buf, '\n');
    each_own(&buf, state, sub, put_entry);
    designstub_fill(&buf, "static const ev_entry *const $0_entries[] = {\n", (const char *const[]){sub->c_name});
    each_of_subsystem(&buf, state, sub, put_pointer);
    designstub_put_str(&buf, "};\n\n");
    put_subsystem_catalog(&buf, state, sub);
    return designstub_finish_file(state, &buf);
}

static bool emit_subsystem_texts(designstub_state *state, const designstub_subsys *sub) {
    core_buf_t buf;
    designstub_begin_file(state, of_subsystem(sub, "$0/BUCK"), &buf);
    designstub_fill(&buf, catalog_buck, (const char *const[]){sub->subsys_name});
    each_library(&buf, state, sub, "        \"//lib/mod/$0/catalog:catalog\",\n");
    designstub_put_str(&buf, catalog_buck_end);
    if (!designstub_finish_file(state, &buf)) return false;
    designstub_begin_file(state, of_subsystem(sub, "$0/README.md"), &buf);
    designstub_fill(&buf, catalog_readme, (const char *const[]){sub->name});
    each_of_subsystem(&buf, state, sub, put_listed);
    return designstub_finish_file(state, &buf);
}

bool designstub_emit_subsystem(designstub_state *state, uint32_t subsys_index) {
    const designstub_subsys *sub = &state->subsystems[subsys_index];
    return emit_subsystem_header(state, subsys_index) && emit_subsystem_source(state, sub) && emit_subsystem_texts(state, sub);
}
