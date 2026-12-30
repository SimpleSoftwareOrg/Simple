#include "apps/factory/projects/projects_event.h"

#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/fmt/sha256/sha256.h"

_Static_assert(SHA256_BYTES == PROJECT_DIGEST_BYTES, "the digest of a project is a SHA-256");

static const char *const projects_answers[] = {
    [PROJECT_NOT_WHOLE] = "its settings are not whole",
    [PROJECT_UNKNOWN] = "its number is not known",
    [PROJECT_OTHER_REPOSITORY] = "this number belongs to another repository for ever; give the new repository a new number",
    [PROJECT_REPOSITORY_IN_USE] = "its repository belongs to another number",
    [PROJECT_NAME_IN_USE] = "its name belongs to another open project; change one of them, start, then change the other",
    [PROJECT_OUT_OF_DATE] = "its version is out of date",
    [PROJECT_NO_ROOM] = "the book of projects is full",
};

static const char projects_no_place[] =
    "it is gone from the list and there is no place left to close it; leave a new project out, start, then add it";

static projects_verdict refuse(uint32_t project, const char *reason, core_buf_t *why) {
    core_buf_put_str(why, core_str_from_cstr("project "));
    core_buf_put_u64(why, project);
    core_buf_put_str(why, core_str_from_cstr(" does not fit the log: "));
    core_buf_put_str(why, core_str_from_cstr(reason));
    return PROJECTS_REFUSED;
}

static void put_line(core_buf_t *into, const char *name, const char *value) {
    core_buf_put_str(into, core_str_from_cstr(name));
    core_buf_put_char(into, '=');
    core_buf_put_str(into, core_str_from_cstr(value));
    core_buf_put_char(into, '\n');
}

static void put_count(core_buf_t *into, const char *name, uint8_t value) {
    core_buf_put_str(into, core_str_from_cstr(name));
    core_buf_put_char(into, '=');
    core_buf_put_u64(into, value);
    core_buf_put_char(into, '\n');
}

static bool digest_of(const projects_row *row, projects_event *event) {
    core_buf_t written;
    if (!core_buf_init(&written, event->written, sizeof event->written)) return false;
    put_line(&written, "name", row->name);
    put_line(&written, "repository", row->repository);
    put_line(&written, "branch", row->branch);
    put_line(&written, "label", row->label);
    put_line(&written, "gate_repository", row->gate_repository);
    put_line(&written, "gate_branch", row->gate_branch);
    put_line(&written, "image", row->image);
    put_line(&written, "tools", row->tools);
    put_line(&written, "checks", row->checks);
    if (row->people[0] != 0) put_line(&written, "people", row->people);
    put_count(&written, "state", row->state);
    put_count(&written, "starts", row->starts);
    put_count(&written, "release", row->release);
    return !core_buf_overflow(&written) && sha256_of(event->written, core_buf_len(&written), event->facts.digest);
}

static uint16_t put_text(projects_event *event, const char *text) {
    size_t len = strlen(text);
    if (event->tail_bytes >= PROJECT_TAIL_MOST) return 0u;
    uint16_t room = core_at_most_u16(PROJECT_TAIL_MOST - event->tail_bytes, PROJECT_TAIL_MOST);
    uint16_t stored = core_at_most_u16(len, room);
    memcpy(event->tail + event->tail_bytes, text, stored);
    event->tail_bytes += stored;
    return stored;
}

static projects_verdict answer(const project_book *book, const projects_event *event, core_buf_t *why) {
    ev_bytes tail = {.bytes = (const unsigned char *)event->tail, .len = event->tail_bytes};
    project_answer said = project_may_set(book, &event->facts, tail);
    return said == PROJECT_TAKEN ? PROJECTS_WRITE : refuse(event->facts.project, projects_answers[said], why);
}

static bool room_for(const projects_ask *ask) {
    uint32_t count = ask->book->count;
    for (uint32_t place = 0; place <= ask->place; place++) {
        if (project_find(ask->book, ask->list->rows[place].number) == NULL) count++;
    }
    return count <= PROJECT_MOST;
}

static void put_row(projects_event *event, const projects_row *row) {
    event->facts.name_bytes = put_text(event, row->name);
    event->facts.repository_bytes = put_text(event, row->repository);
    event->facts.branch_bytes = put_text(event, row->branch);
    event->facts.label_bytes = put_text(event, row->label);
}

static projects_verdict told(const projects_ask *ask, projects_event *event, core_buf_t *why) {
    const projects_row *row = &ask->list->rows[ask->place];
    const project_book *book = ask->book;
    const project_row *known = project_find(book, row->number);
    event->facts = (project_set){.project = row->number, .version = 1, .digest_form = PROJECT_DIGEST_FORM, .state = row->state,
                                 .starts = row->starts, .release = row->release, .forge = PROJECT_FORGE_GITHUB};
    if (!digest_of(row, event)) return refuse(row->number, "its settings are too long", why);
    if (known == NULL && !room_for(ask)) return refuse(row->number, projects_answers[PROJECT_NO_ROOM], why);
    if (known != NULL) {
        if (known->facts.digest_form == PROJECT_DIGEST_FORM &&
            memcmp(known->facts.digest, event->facts.digest, PROJECT_DIGEST_BYTES) == 0) {
            return PROJECTS_SAME;
        }
        event->facts.version = known->facts.version + 1u;
    }
    put_row(event, row);
    return answer(book, event, why);
}

static const project_row *gone(const projects_list *list, uint32_t place, const project_book *book) {
    uint32_t left = place;
    for (uint32_t index = 0; index < book->count && index < PROJECT_MOST; index++) {
        const project_row *row = &book->rows[index];
        if (row->facts.state != PROJECT_OPEN || projects_find(list, row->facts.project) != NULL) continue;
        if (left == 0u) return row;
        left--;
    }
    return NULL;
}

static bool put_part(projects_event *event, core_str_t text) {
    uint16_t stored = 0;
    if (event->tail_bytes >= PROJECT_TAIL_MOST) return false;
    if (!core_narrow_u16(text.len, &stored) || stored > PROJECT_TAIL_MOST - event->tail_bytes) return false;
    memcpy(event->tail + event->tail_bytes, text.ptr, stored);
    event->tail_bytes += stored;
    return true;
}

static projects_verdict closed(const project_row *row, const project_book *book, projects_event *event, core_buf_t *why) {
    project_texts texts = project_texts_of(row);
    event->facts = row->facts;
    event->facts.version = row->facts.version + 1u;
    event->facts.state = PROJECT_CLOSED;
    event->facts.question = 0;
    event->facts.set_by = 0;
    if (!sha256_of(row->facts.digest, PROJECT_DIGEST_BYTES, event->facts.digest)) return PROJECTS_REFUSED;
    if (!put_part(event, texts.name) || !put_part(event, texts.repository) || !put_part(event, texts.branch) ||
        !put_part(event, texts.label)) {
        return refuse(row->facts.project, projects_answers[PROJECT_NOT_WHOLE], why);
    }
    return answer(book, event, why);
}

projects_verdict projects_event_at(const projects_ask *ask, projects_event *event, core_buf_t *why) {
    const projects_list *list = ask->list;
    const project_row *row = gone(list, PROJECTS_MOST - list->count, ask->book);
    event->tail_bytes = 0;
    if (row != NULL) return refuse(row->facts.project, projects_no_place, why);
    if (ask->place < list->count) return told(ask, event, why);
    row = gone(list, ask->place - list->count, ask->book);
    return row == NULL ? PROJECTS_SAME : closed(row, ask->book, event, why);
}
