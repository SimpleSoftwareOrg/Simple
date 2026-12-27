#include <string.h>

#include "apps/factory/projects/src/projects_inner.h"

typedef struct projects_reading {
    projects_list *list;
    core_buf_t *why;
    uint32_t line;
    uint32_t seen;
} projects_reading;

const char projects_file[] = "projects.conf";

static void say(core_buf_t *why, const char *text) {
    core_buf_put_str(why, core_str_from_cstr(text));
}

static bool refuse_line(const projects_reading *reading, const char *rule) {
    say(reading->why, "factory: projects.conf line ");
    core_buf_put_u64(reading->why, reading->line);
    say(reading->why, ": ");
    say(reading->why, rule);
    say(reading->why, "\n");
    return false;
}

static bool refuse_row(core_buf_t *why, uint32_t number, const char *text, const char *word) {
    say(why, "factory: projects.conf: project ");
    core_buf_put_u64(why, number);
    say(why, text);
    say(why, word);
    say(why, "\n");
    return false;
}

static bool row_whole(const projects_reading *reading) {
    const projects_row *row;
    if (reading->list->count == 0u) return true;
    row = &reading->list->rows[reading->list->count - 1u];
    for (uint32_t index = 0; index < PROJECTS_KEYS; index++) {
        if (!projects_keys[index].needed || (reading->seen >> index & 1u) != 0u) continue;
        return refuse_row(reading->why, row->number, " has no line ", projects_keys[index].name);
    }
    if ((row->gate_repository[0] == 0) != (row->gate_branch[0] == 0)) {
        return refuse_row(reading->why, row->number, " must have both gate_repository and gate_branch, or none of them", "");
    }
    if (row->tools[0] != 0 && row->gate_repository[0] == 0) {
        return refuse_row(reading->why, row->number, " has tools but no gate: the folder is put into the gate of the clone", "");
    }
    return true;
}

static bool next_row(projects_reading *reading) {
    if (!row_whole(reading)) return false;
    if (reading->list->count == PROJECTS_MOST) return refuse_line(reading, "more than 5 projects");
    reading->list->rows[reading->list->count].state = PROJECT_OPEN;
    reading->list->count++;
    reading->seen = 0;
    return true;
}

static uint32_t key_of(core_str_t name) {
    uint32_t index = 0;
    while (index < PROJECTS_KEYS && !core_str_eq(core_str_from_cstr(projects_keys[index].name), name)) index++;
    return index;
}

static bool take_pair(projects_reading *reading, core_str_t name, core_str_t value) {
    uint32_t key = key_of(name);
    projects_row *row;
    if (key == PROJECTS_KEYS) return refuse_line(reading, "a name that is not known");
    if (key == PROJECTS_KEY_NUMBER && !next_row(reading)) return false;
    if (reading->list->count == 0u) return refuse_line(reading, "a line before the first project=NUMBER");
    if ((reading->seen >> key & 1u) != 0u) return refuse_line(reading, "a name that this project has already");
    row = &reading->list->rows[reading->list->count - 1u];
    reading->seen |= 1u << key;
    return projects_put(row, &projects_keys[key], value) || refuse_line(reading, projects_keys[key].rule);
}

static bool take_line(projects_reading *reading, core_str_t line) {
    core_str_t name;
    core_str_t value;
    if (line.len == 0u || line.ptr[0] == '#') return true;
    if (!core_str_split_once(line, core_str_from_cstr("="), &name, &value)) return refuse_line(reading, "not NAME=value");
    return take_pair(reading, name, value);
}

static bool beside_others(const projects_list *list, core_buf_t *why, uint32_t last) {
    const projects_row *row = &list->rows[last];
    for (uint32_t index = 0; index < last; index++) {
        const projects_row *other = &list->rows[index];
        if (other->number == row->number) return refuse_row(why, row->number, " is there twice", "");
        if (projects_same(other->name, row->name)) return refuse_row(why, row->number, " has the name of another one", "");
        if (projects_same(other->repository, row->repository)) {
            return refuse_row(why, row->number, " has the repository of another one", "");
        }
    }
    return true;
}

static bool list_whole(const projects_reading *reading) {
    const projects_list *list = reading->list;
    if (!row_whole(reading)) return false;
    for (uint32_t index = 1; index < list->count; index++) {
        if (!beside_others(list, reading->why, index)) return false;
    }
    if (projects_find(list, PROJECTS_FIRST) != NULL) return true;
    return refuse_row(reading->why, PROJECTS_FIRST, " is not there: it may be closed, but it stays in the file", "");
}

bool projects_read(core_str_t bytes, projects_list *list, core_buf_t *why) {
    projects_reading reading = {.list = list, .why = why};
    core_str_t rest = bytes;
    memset(list, 0, sizeof *list);
    if (bytes.len > PROJECTS_FILE_MOST) {
        say(why, "factory: projects.conf must have at most 8,192 bytes\n");
        return false;
    }
    while (rest.len > 0u) {
        core_str_t line;
        reading.line++;
        (void)core_str_split_once(rest, core_str_from_cstr("\n"), &line, &rest);
        if (!take_line(&reading, line)) return false;
    }
    return list_whole(&reading);
}

const projects_row *projects_find(const projects_list *list, uint32_t number) {
    uint32_t count = list->count < PROJECTS_MOST ? list->count : PROJECTS_MOST;
    for (uint32_t index = 0; index < count; index++) {
        if (list->rows[index].number == number) return &list->rows[index];
    }
    return NULL;
}
