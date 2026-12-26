#include <stddef.h>
#include <stdint.h>

#include "tools/lake/names/lakenames.h"
#include "tools/lake/names/src/lakenames_line.h"

typedef struct listed_scope {
    lakenames_line *line;
    uint32_t number;
    const ev_system *system;
    const ev_catalog *catalog;
    const char *folder;
} listed_scope;

static const char *const scalar_words[] = {"", "u8", "u16", "u32", "u64", "i8", "i16", "i32", "i64", "char"};
static const char *const role_words[] = {"plain", "reserved", "part", "count"};
static const char *const border_words[] = {"", "internal", "external"};
static const char *const tail_words[] = {"none", "text", "records"};

static const ev_catalog *scope_of(const ev_system *system, uint32_t index) {
    if (index == 0) return &ev_rt_catalog;
    if (index <= system->subsystem_count) return system->subsystems[index - 1].catalog;
    return system->foreign;
}

static const char *folder_of(const lakenames_request *request, const ev_catalog *catalog) {
    for (uint32_t row = 0; row < request->place_count; row++) {
        if (request->places[row].catalog == catalog) return request->places[row].folder;
    }
    return NULL;
}

static const ev_catalog *system_without_folder(const lakenames_request *request, const ev_system *system) {
    for (uint32_t index = 0; index <= system->subsystem_count + 1u; index++) {
        const ev_catalog *catalog = scope_of(system, index);
        if (catalog != NULL && folder_of(request, catalog) == NULL) return catalog;
    }
    return NULL;
}

const ev_catalog *lakenames_without_folder(const lakenames_request *request) {
    for (uint32_t index = 0; index < request->application->system_count; index++) {
        const ev_catalog *catalog = system_without_folder(request, request->application->systems[index]);
        if (catalog != NULL) return catalog;
    }
    return NULL;
}

static void put_fields(lakenames_line *line, const char *word, const ev_field *fields, uint32_t count) {
    for (uint32_t index = 0; index < count; index++) {
        const ev_field *field = &fields[index];
        lakenames_put_text(line, word);
        lakenames_next_text(line, field->name);
        lakenames_next_text(line, scalar_words[field->scalar]);
        lakenames_next_number(line, field->offset);
        lakenames_next_number(line, field->count);
        lakenames_next_text(line, role_words[field->role]);
        lakenames_put_text(line, "\n");
    }
}

static void put_kind(const listed_scope *scope, uint32_t kind, const ev_entry *entry) {
    lakenames_put_text(scope->line, "kind");
    lakenames_next_number(scope->line, scope->number);
    lakenames_next_number(scope->line, kind);
    lakenames_next_text(scope->line, scope->system->name);
    lakenames_next_text(scope->line, scope->catalog->name);
    lakenames_next_text(scope->line, entry->name);
    lakenames_next_text(scope->line, border_words[entry->border]);
    lakenames_next_number(scope->line, entry->fixed_bytes);
    lakenames_next_text(scope->line, tail_words[entry->tail]);
    lakenames_next_number(scope->line, entry->tail_max_bytes);
    lakenames_next_number(scope->line, entry->tail_record_bytes);
    lakenames_next_text(scope->line, scope->folder);
    lakenames_put_text(scope->line, "\n");
}

static void put_scope(const listed_scope *scope) {
    const ev_catalog *catalog = scope->catalog;
    for (uint32_t index = 0; index < catalog->entry_count; index++) {
        const ev_entry *entry = catalog->entries[index];
        put_kind(scope, (uint32_t)catalog->scope * EV_SCOPE_KINDS + index, entry);
        put_fields(scope->line, "field", entry->fields, entry->field_count);
        put_fields(scope->line, "record", entry->tail_fields, entry->tail_field_count);
    }
}

static void put_system(const lakenames_request *request, lakenames_line *line, uint32_t number) {
    const ev_system *system = request->application->systems[number - 1];
    for (uint32_t index = 0; index <= system->subsystem_count + 1u; index++) {
        const ev_catalog *catalog = scope_of(system, index);
        if (catalog != NULL) put_scope(&(listed_scope){line, number, system, catalog, folder_of(request, catalog)});
    }
}

lakenames_rc lakenames_print(const lakenames_request *request) {
    lakenames_line line = {request->write, request->context, false};
    if (lakenames_without_folder(request) != NULL) return LAKENAMES_NO_FOLDER;
    lakenames_put_text(&line, "lakenames");
    lakenames_next_number(&line, 1);
    lakenames_next_text(&line, request->application->name);
    lakenames_put_text(&line, "\n");
    for (uint32_t number = 1; number <= request->application->system_count; number++) put_system(request, &line, number);
    return line.failed ? LAKENAMES_OUTPUT : LAKENAMES_OK;
}
