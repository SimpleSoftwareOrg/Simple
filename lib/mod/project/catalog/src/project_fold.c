#include <string.h>

#include "lib/mod/project/catalog/project_book.h"
#include "lib/mod/project/catalog/src/project_inner.h"

typedef struct text_part {
    core_str_t *into;
    uint32_t len;
    uint32_t most;
} text_part;

bool project_texts_in(const project_set *event, ev_bytes tail, project_texts *texts) {
    const text_part parts[] = {{&texts->name, event->name_bytes, PROJECT_NAME_MOST},
                               {&texts->repository, event->repository_bytes, PROJECT_REPOSITORY_MOST},
                               {&texts->branch, event->branch_bytes, PROJECT_BRANCH_MOST},
                               {&texts->label, event->label_bytes, PROJECT_LABEL_MOST}};
    uint32_t place = 0;
    for (size_t index = 0; index < sizeof parts / sizeof parts[0]; index++) {
        if (parts[index].len == 0u || parts[index].len > parts[index].most) return false;
        if (parts[index].len > tail.len - place) return false;
        *parts[index].into = (core_str_t){(const char *)tail.bytes + place, parts[index].len};
        place += parts[index].len;
    }
    return true;
}

static bool same_repository(const project_row *row, const project_set *event, const project_texts *texts) {
    return row->facts.forge == event->forge && project_same_word(project_texts_of(row).repository, texts->repository);
}

static project_answer beside_others(const project_book *book, const project_set *event, const project_texts *texts) {
    const project_row *named = project_named(book, texts->name);
    uint32_t count = project_count(book);
    for (uint32_t index = 0; index < count; index++) {
        const project_row *row = &book->rows[index];
        if (row->facts.project != event->project && same_repository(row, event, texts)) return PROJECT_REPOSITORY_IN_USE;
    }
    if (event->state == PROJECT_OPEN && named != NULL && named->facts.project != event->project) return PROJECT_NAME_IN_USE;
    return PROJECT_TAKEN;
}

static project_answer against_own(const project_row *row, const project_set *event, const project_texts *texts) {
    uint32_t version = row == NULL ? 0u : row->facts.version;
    if (row != NULL && !same_repository(row, event, texts)) return PROJECT_OTHER_REPOSITORY;
    return event->version > version && event->version - version == 1u ? PROJECT_TAKEN : PROJECT_OUT_OF_DATE;
}

project_answer project_may_set(const project_book *book, const project_set *event, ev_bytes tail) {
    const project_row *row = project_find(book, event->project);
    project_texts texts;
    project_answer answer;
    if (event->project == 0u || !project_texts_in(event, tail, &texts)) return PROJECT_NOT_WHOLE;
    answer = against_own(row, event, &texts);
    if (answer != PROJECT_TAKEN) return answer;
    if (row == NULL && project_count(book) == PROJECT_MOST) return PROJECT_NO_ROOM;
    return beside_others(book, event, &texts);
}

project_answer project_may_hold(const project_book *book, const project_held *event) {
    if (event->holder < PROJECT_BY_PERSON || event->holder > PROJECT_HOLDERS) return PROJECT_NOT_WHOLE;
    if (event->act != PROJECT_HOLDS && event->act != PROJECT_LIFTS) return PROJECT_NOT_WHOLE;
    if (event->act == PROJECT_HOLDS && event->runs == PROJECT_RUNS_NOT_SAID) return PROJECT_NOT_WHOLE;
    return project_find(book, event->project) == NULL ? PROJECT_UNKNOWN : PROJECT_TAKEN;
}

static void count_refused(project_book *book) {
    if (book->refused < UINT32_MAX) book->refused++;
}

static project_row *place_of(project_book *book, uint32_t project) {
    uint32_t count = project_count(book);
    for (uint32_t index = 0; index < count; index++) {
        if (book->rows[index].facts.project == project) return &book->rows[index];
    }
    return count < PROJECT_MOST ? &book->rows[count] : NULL;
}

static void put_text(char *into, size_t room, core_str_t text) {
    memset(into, 0, room);
    memcpy(into, text.ptr, text.len);
}

void project_book_on_set(project_book *book, const ev_head *head, const project_set *event, ev_bytes tail) {
    project_row *row = place_of(book, event->project);
    project_texts texts;
    if (row == NULL || project_may_set(book, event, tail) != PROJECT_TAKEN || !project_texts_in(event, tail, &texts)) {
        count_refused(book);
        return;
    }
    if (row->facts.project == 0u) book->count++;
    row->facts = *event;
    row->seq = head->seq;
    row->time_us = head->time_us;
    put_text(row->name, sizeof row->name, texts.name);
    put_text(row->repository, sizeof row->repository, texts.repository);
    put_text(row->branch, sizeof row->branch, texts.branch);
    put_text(row->label, sizeof row->label, texts.label);
}

static void put_hold(project_hold *hold, const ev_head *head, const project_held *event, ev_bytes tail) {
    uint32_t given = event->note_bytes < tail.len ? event->note_bytes : tail.len;
    uint16_t note = given < PROJECT_NOTE_MOST ? event->note_bytes : PROJECT_NOTE_MOST;
    if (given < note) note = 0;
    *hold = (project_hold){.seq = head->seq, .question = event->question, .reference = event->reference,
                           .time_us = head->time_us, .person = event->person, .note_bytes = note, .runs = event->runs,
                           .writer = event->writer, .held = 1};
    if (note > 0u) memcpy(hold->note, tail.bytes, note);
}

void project_book_on_held(project_book *book, const ev_head *head, const project_held *event, ev_bytes tail) {
    project_row *row = place_of(book, event->project);
    project_hold *hold;
    if (row == NULL || project_may_hold(book, event) != PROJECT_TAKEN) {
        count_refused(book);
        return;
    }
    hold = &row->holds[event->holder - 1u];
    if (event->act == PROJECT_HOLDS) put_hold(hold, head, event, tail);
    else memset(hold, 0, sizeof *hold);
}
