#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/mod/relbook/catalog/src/relbook_inner.h"

static uint8_t words_of(const relplan_step *step) {
    uint8_t words = 0;
    if (step->good) words |= RELBOOK_GOOD;
    if (step->yes) words |= RELBOOK_YES;
    if (step->figure_count > 0u) words |= RELBOOK_NAMED;
    return words;
}

static void keep_step(relbook_row *row, const relplan *plan, uint32_t place) {
    const relplan_step *step = &plan->steps[place];
    relbook_step *kept = &row->steps[place];
    kept->value = step->value;
    kept->parts = step->parts;
    kept->wait_s = step->wait_s;
    kept->answers = step->answers;
    kept->kind = core_at_most_u8(step->kind, RELPLAN_KINDS - 1u);
    kept->waits = core_at_most_u8(relplan_waits(plan, place), RELPLAN_WAITS_UNLESS_GOOD);
    kept->words = words_of(step);
    if (step->property.len == 0u) return;
    ptrdiff_t offset = step->property.ptr - row->text;
    uint16_t property_at = 0;
    uint16_t property_bytes = 0;
    if (offset < 0 || !core_narrow_u16((uint64_t)offset, &property_at) || !core_narrow_u16(step->property.len, &property_bytes)) return;
    kept->property_at = property_at;
    kept->property_bytes = property_bytes;
}

static void keep_steps(relbook_book *book, relbook_row *row) {
    relplan_refusal why;
    if (relplan_read(relbook_plan(row), row->way == RELEASE_AS_SWITCH ? RELPLAN_SWITCH : RELPLAN_FILE, &book->reading, &why)) {
        row->step_count = core_at_most_u16(book->reading.count, RELEASE_STEPS_MOST);
        for (uint32_t place = 0; place < row->step_count; place++) keep_step(row, &book->reading, place);
    }
    memset(&book->reading, 0, sizeof book->reading);
}

static void write_row(relbook_row *row, const release_ordered *event, ev_bytes tail) {
    memset(row, 0, sizeof *row);
    row->release = event->release;
    row->approval = event->approval;
    row->approval_what = event->approval_what;
    row->approved_by = event->approved_by;
    row->person = event->person;
    row->project = event->project;
    memcpy(row->piece, event->piece, sizeof row->piece);
    memcpy(row->old_digest, event->old_digest, sizeof row->old_digest);
    memcpy(row->new_digest, event->new_digest, sizeof row->new_digest);
    memcpy(row->mark, event->mark, sizeof row->mark);
    memcpy(row->commit, event->commit, sizeof row->commit);
    row->name_bytes = event->name_bytes;
    row->plan_bytes = event->plan_bytes;
    row->declaration_bytes = event->declaration_bytes;
    row->replay = event->replay;
    row->way = event->way;
    memcpy(row->text, tail.bytes, tail.len);
}

static bool text_fits(const release_ordered *event, ev_bytes tail) {
    uint32_t bytes = (uint32_t)event->name_bytes + event->plan_bytes + event->declaration_bytes;
    return tail.bytes != NULL && event->name_bytes > 0u && event->name_bytes <= RELEASE_NAME_MOST && bytes == tail.len &&
           bytes <= RELEASE_TEXT_MOST;
}

static bool take_number(relbook_book *book, const release_ordered *event) {
    relbook_project *project;
    if (event->release == 0u || event->release - 1u != relbook_last(book, event->project)) return false;
    project = relbook_take_project(book, event->project);
    if (project != NULL) project->last = event->release;
    return project != NULL;
}

void relbook_book_on_ordered(relbook_book *book, const ev_head *head, const release_ordered *event, ev_bytes tail) {
    core_str_t name = {(const char *)tail.bytes, event->name_bytes};
    relbook_row *row;
    (void)head;
    if (!text_fits(event, tail)) return;
    relbook_note_yes(book, event->approval_what, event->approval);
    if (!take_number(book, event) || !relbook_room(book, event->project, name)) return;
    row = &book->rows[book->count];
    write_row(row, event, tail);
    row->system = relbook_take_system(book, event->project, name);
    if (event->way == RELEASE_AS_FILE || event->way == RELEASE_AS_SWITCH) keep_steps(book, row);
    book->count++;
}
