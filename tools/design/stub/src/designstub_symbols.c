#include <string.h>

#include "tools/design/stub/src/designstub_internal.h"

static bool is_reserved(core_str_t symbol) {
    static const char *const heads[] = {"ev_", "EV_", "ctest_", "CTEST_", "t_"};
    for (size_t index = 0; index < sizeof heads / sizeof heads[0]; index++) {
        if (core_str_starts_with(symbol, core_str_from_cstr(heads[index]))) return true;
    }
    return symbol.len > 2u && memcmp(symbol.ptr + symbol.len - 2u, "_t", 2u) == 0;
}

static uint64_t hash_of(core_str_t symbol) {
    uint64_t hash = 14695981039346656037u;
    for (size_t index = 0; index < symbol.len; index++) hash = (hash ^ (unsigned char)symbol.ptr[index]) * 1099511628211u;
    return hash;
}

static bool is_known(const designstub_state *state, uint64_t hash) {
    for (uint32_t index = 0; index < state->symbol_count; index++) {
        if (state->symbols[index] == hash) return true;
    }
    return false;
}

static bool refuse(designstub_state *state, designstub_place where, const char *form, const char *symbol) {
    core_buf_t buf;
    (void)core_buf_init(&buf, state->scratch_message, sizeof state->scratch_message);
    designstub_fill(&buf, form, (const char *const[]){symbol});
    return designstub_state_error(state, where, (designstub_msg){"name_collision", state->scratch_message});
}

bool designstub_add_symbol(designstub_state *state, designstub_place where, const char *symbol) {
    core_str_t text = core_str_from_cstr(symbol);
    uint64_t hash = hash_of(text);
    if (is_reserved(text)) return refuse(state, where, "the C name $0 belongs to the runtime, the tests or the C library", symbol);
    if (is_known(state, hash)) return refuse(state, where, "the C name $0 is needed twice in this design", symbol);
    state->symbols[state->symbol_count++] = hash;
    return true;
}

bool designstub_add_symbols(designstub_state *state, designstub_place where, const char *const *forms, const char *const *words) {
    for (uint32_t index = 0; forms[index] != NULL; index++) {
        char symbol[DESIGNSTUB_SYMBOL_BYTES];
        core_buf_t buf;
        (void)core_buf_init(&buf, symbol, sizeof symbol);
        designstub_fill(&buf, forms[index], words);
        if (!designstub_add_symbol(state, where, symbol)) return false;
    }
    return true;
}

bool designstub_add_guard(designstub_state *state, designstub_place where, designstub_target header) {
    designstub_join(state->scratch_path, header);
    designstub_make_guard(state->scratch_path);
    return designstub_add_symbol(state, where, state->scratch_path);
}

static bool name_event(designstub_state *state, uint32_t event_index) {
    static const char *const forms[] = {"$0", "$0_entry", "$0_fields", NULL};
    const designstub_event *event = &state->events[event_index];
    if (!event->used) return true;
    return designstub_add_symbols(state, designstub_file_place(state, event->file, event->line), forms,
                                  (const char *const[]){event->c_name});
}

static const char library_header[] = "lib/mod/$1/catalog/$1_catalog.h";

static bool name_library(designstub_state *state, uint32_t library_index) {
    static const char *const forms[] = {"$0_library", "$0_entries", NULL};
    const designstub_library *library = &state->libraries[library_index];
    const designstub_event *event = &state->events[library->first_event];
    designstub_place where = designstub_file_place(state, event->file, event->line);
    if (!designstub_add_guard(state, where, (designstub_target){.form = library_header, .name = library->name})) return false;
    return designstub_add_symbols(state, where, forms, (const char *const[]){library->name});
}

static bool name_kinds(designstub_state *state, const designstub_subsys *sub, designstub_place where) {
    static const char *const forms[] = {"$0_$1", NULL};
    for (uint32_t index = 0; index < state->event_count; index++) {
        const char *const words[] = {sub->upper_name, state->events[index].upper_name};
        if (sub->uses[index] && !designstub_add_symbols(state, where, forms, words)) return false;
    }
    return true;
}

static bool name_subsystem(designstub_state *state, uint32_t subsys_index) {
    static const char *const forms[] = {"$0_catalog", "$0_entries", "$0_libraries", "$1_SCOPE", NULL};
    const designstub_subsys *sub = &state->subsystems[subsys_index];
    designstub_place where = designstub_file_place(state, sub->file, state->check.files[sub->file].name_line);
    designstub_target header = {.form = "$0/$1_catalog.h", .folder = sub->folder, .name = sub->subsys_name};
    if (!designstub_add_symbols(state, where, forms, (const char *const[]){sub->c_name, sub->upper_name})) return false;
    return designstub_add_guard(state, where, header) && name_kinds(state, sub, where);
}

static bool folder_is_free(designstub_state *state, const designstub_module *mod, designstub_place where) {
    bool taken = false;
    for (uint32_t index = 0; index < state->subsys_count; index++) {
        if (strcmp(state->subsystems[index].folder, mod->folder) == 0) taken = true;
    }
    for (uint32_t index = 0; index < state->library_count; index++) {
        designstub_join(state->scratch_path, (designstub_target){.form = "lib/mod/$1/catalog", .name = state->libraries[index].name});
        if (strcmp(state->scratch_path, mod->folder) == 0) taken = true;
    }
    if (!taken) return true;
    return designstub_state_error(state, where, (designstub_msg){"folder_twice", "the module folder is the folder of a draft catalog"});
}

static bool name_module(designstub_state *state, uint32_t mod_index) {
    static const char *const forms[] = {"$0_module", "$0_state", "$0_scratch", "$0_not_built_yet", "$0_handlers", NULL};
    static const char *const handler_forms[] = {"$0_thunk_$1", "$0_on_$1", NULL};
    const designstub_module *mod = &state->modules[mod_index];
    designstub_place where = designstub_file_place(state, mod->file, mod->line);
    designstub_target header = {.form = "$0/$1.h", .folder = mod->folder, .name = mod->name};
    designstub_target part = {.form = "$0/src/$1_part.h", .folder = mod->folder, .name = mod->name};
    if (!folder_is_free(state, mod, where)) return false;
    if (!designstub_add_symbols(state, where, forms, (const char *const[]){mod->name})) return false;
    if (!designstub_add_guard(state, where, header) || !designstub_add_guard(state, where, part)) return false;
    for (uint32_t index = 0; index < mod->handler_count; index++) {
        const char *const words[] = {mod->name, state->events[mod->handlers[index]].c_name};
        if (!designstub_add_symbols(state, where, handler_forms, words)) return false;
    }
    return true;
}

static bool name_each(designstub_state *state, uint32_t count, bool (*name)(designstub_state *, uint32_t)) {
    for (uint32_t index = 0; index < count; index++) {
        if (!name(state, index)) return false;
    }
    return true;
}

bool designstub_name_all(designstub_state *state) {
    return name_each(state, state->event_count, name_event) && name_each(state, state->subsys_count, name_subsystem) &&
           name_each(state, state->library_count, name_library) && name_each(state, state->module_count, name_module);
}
