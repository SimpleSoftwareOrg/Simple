#include "lib/base/core/narrow.h"
#include "lib/view/projectarg/projectarg.h"

#include <stdbool.h>
#include <stddef.h>

enum { ARG_PLAIN_FIRST = 0x20, ARG_PLAIN_LAST = 0x7E, ARG_SMALL = 0x20 };

const char projectarg_name[] = "project";

static const args_field arg_field = {.name = projectarg_name, .missing = NULL,
                                     .wrong = "project must be the name of a project or its number, from 1 to 999; leave it out for project 1",
                                     .bad = NULL, .low = PROJECTARG_FIRST, .high = PROJECTARG_MOST};

static void put_name(core_buf_t *text, core_str_t name) {
    for (size_t place = 0; place < name.len; place++) {
        unsigned char letter = (unsigned char)name.ptr[place];
        bool plain = letter >= ARG_PLAIN_FIRST && letter <= ARG_PLAIN_LAST;
        if (plain) core_buf_put_char(text, name.ptr[place]);
        else core_buf_put_char(text, '?');
    }
}

static void put_project(core_buf_t *text, const project_row *row, const char *after) {
    put_name(text, project_texts_of(row).name);
    core_buf_put_str(text, core_str_from_cstr(" ("));
    core_buf_put_u64(text, row->facts.project);
    core_buf_put_str(text, core_str_from_cstr(after));
}

void projectarg_put(core_buf_t *text, const project_row *row) {
    put_project(text, row, ")");
}

static bool is_closed(const project_row *row) {
    return row->facts.state == PROJECT_CLOSED;
}

void projectarg_unknown(args_reader *reader, const project_book *projects) {
    if (args_failing(reader)) return;
    args_fail(reader, "there is no such project");
    if (projects == NULL || projects->count == 0u) return;
    core_buf_put_str(reader->text, core_str_from_cstr("; the projects are: "));
    for (uint32_t index = 0; index < projects->count && index < PROJECT_MOST; index++) {
        if (index > 0u) core_buf_put_str(reader->text, core_str_from_cstr(", "));
        put_project(reader->text, &projects->rows[index], is_closed(&projects->rows[index]) ? ", closed)" : ")");
    }
}

static uint8_t small_letter(char letter) {
    uint8_t byte = (uint8_t)letter;
    return byte >= 'A' && byte <= 'Z' ? (byte | ARG_SMALL) & UINT8_MAX : byte;
}

static bool same_name(core_str_t first, core_str_t second) {
    if (first.len != second.len) return false;
    for (size_t place = 0; place < first.len; place++) {
        if (small_letter(first.ptr[place]) != small_letter(second.ptr[place])) return false;
    }
    return true;
}

static const project_row *closed_named(const project_book *projects, core_str_t name) {
    const project_row *found = NULL;
    for (uint32_t index = 0; index < projects->count && index < PROJECT_MOST; index++) {
        const project_row *row = &projects->rows[index];
        if (is_closed(row) && same_name(project_texts_of(row).name, name)) found = row;
    }
    return found;
}

static void fail_named(args_reader *reader, const project_book *projects, core_str_t name) {
    const project_row *closed = projects == NULL ? NULL : closed_named(projects, name);
    if (closed == NULL || args_failing(reader)) {
        projectarg_unknown(reader, projects);
        return;
    }
    args_fail(reader, "the project ");
    projectarg_put(reader->text, closed);
    core_buf_put_str(reader->text, core_str_from_cstr(" is closed; only its number names it now"));
}

static const project_row *row_named(args_reader *reader, const project_book *projects) {
    core_str_t name = {.ptr = NULL, .len = 0};
    const project_row *row = NULL;
    if (args_string(reader, &arg_field, &name) == ARGS_GIVEN && projects != NULL) row = project_named(projects, name);
    if (row == NULL) fail_named(reader, projects, name);
    return row;
}

static const project_row *row_numbered(args_reader *reader, const project_book *projects, uint32_t *project) {
    const project_row *row = NULL;
    uint64_t number = args_u64_or(reader, &arg_field, PROJECTARG_FIRST);
    if (!core_narrow_u32(number, project)) {
        *project = 0u;
        return NULL;
    }
    if (projects == NULL || projects->count == 0u) return NULL;
    row = project_find(projects, *project);
    if (row == NULL) projectarg_unknown(reader, projects);
    return row;
}

const project_row *projectarg_read(args_reader *reader, const project_book *projects, uint32_t *project) {
    const project_row *row;
    if (json_type(args_value(reader, projectarg_name)) != JSON_STRING) return row_numbered(reader, projects, project);
    row = row_named(reader, projects);
    *project = row == NULL ? 0u : row->facts.project;
    return row;
}

uint32_t projectarg_number(args_reader *reader, const project_book *projects) {
    uint32_t project = 0;
    const project_row *row = projectarg_read(reader, projects, &project);
    return row == NULL ? project : row->facts.project;
}
