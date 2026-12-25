#include "lib/ds/docsbook/tests/docsbook_kit.h"

#include <stddef.h>
#include <string.h>

enum { ROOM = 8448, NO_ITEM = 0, FEW_WAITING = 64 };

static docs_book book;
static docs_book second;
static int64_t now_us;
static uint64_t last_number;
static _Alignas(8) unsigned char room[ROOM];

int64_t docsbook_time(int64_t day) {
    return day < 0 ? INT64_MIN : day * INT64_C(86400000000);
}

void docsbook_day(int64_t day) {
    now_us = docsbook_time(day);
}

uint64_t docsbook_number(void) {
    return last_number;
}

docs_book *docsbook_now(void) {
    return &book;
}

docs_book *docsbook_second(void) {
    return &second;
}

docs_book *docsbook_open(uint32_t documents) {
    memset(&book, 0, sizeof book);
    book.limits.documents = documents;
    last_number = 0;
    docsbook_day(DOCSBOOK_FIRST_DAY);
    return &book;
}

static uint32_t rows_used(uint32_t written, uint32_t most) {
    return written < most ? written : most;
}

static void clear_rows(void) {
    const docs_counts *counts = &book.counts;
    uint64_t reasons = counts->reason_bytes < sizeof book.reasons ? counts->reason_bytes : sizeof book.reasons;
    memset(book.commits, 0, counts->commits * sizeof book.commits[0]);
    memset(book.handed_first, 0, sizeof book.handed_first);
    memset(book.handed, 0, rows_used(counts->handed, DOCS_BOOK_HANDED) * sizeof book.handed[0]);
    memset(book.answered, 0, rows_used(counts->answered, DOCS_BOOK_ANSWERS) * sizeof book.answered[0]);
    memset(book.waiting, 0, FEW_WAITING * sizeof book.waiting[0]);
    memset(book.links, 0, counts->links_end * sizeof book.links[0]);
    memset(book.slots, 0, counts->documents_end * sizeof book.slots[0]);
    memset(book.sheets, 0, counts->documents_end * sizeof book.sheets[0]);
    memset(book.targets, 0, counts->target_end);
    memset(book.reasons, 0, reasons);
    memset(book.places, 0, counts->all * sizeof book.places[0]);
    memset(book.lines, 0, counts->all * sizeof book.lines[0]);
}

docs_book *docsbook_reopen(uint32_t documents) {
    clear_rows();
    memset(&book, 0, offsetof(docs_book, commits));
    book.limits.documents = documents;
    last_number = 0;
    docsbook_day(DOCSBOOK_FIRST_DAY);
    return &book;
}

static uint32_t number_of(uint64_t item) {
    uint32_t number = 0;
    memcpy(&number, &item, sizeof number);
    return number;
}

static uint32_t text_bytes(const ev_entry *entry, const unsigned char *event) {
    uint32_t bytes = 0;
    for (uint16_t index = 0; index < entry->field_count; index++) {
        uint16_t part = 0;
        if (entry->fields[index].role == EV_TAIL_PART) memcpy(&part, event + entry->fields[index].offset, sizeof part);
        bytes += part;
    }
    return bytes;
}

docs_record docsbook_record(const ev_entry *entry, const void *event, const char *text) {
    uint32_t bytes = text == NULL ? 0 : text_bytes(entry, event);
    memset(room, 0, sizeof room);
    memcpy(room, event, entry->fixed_bytes);
    if (bytes != 0) memcpy(room + entry->fixed_bytes, text, bytes);
    return (docs_record){.entry = entry, .event = room, .number = last_number + 1, .time_us = now_us, .bytes = entry->fixed_bytes + bytes};
}

docs_answer docsbook_ask(const ev_entry *entry, const void *event, const char *text) {
    docs_record record = docsbook_record(entry, event, text);
    return docs_book_check(&book, &record);
}

docs_answer docsbook_put(const ev_entry *entry, const void *event, const char *text) {
    docs_record record = docsbook_record(entry, event, text);
    last_number++;
    return docs_book_fold(&book, &record);
}

void docsbook_digest(uint8_t digest[DOCS_DIGEST_BYTES], uint64_t text) {
    memset(digest, 0, DOCS_DIGEST_BYTES);
    memcpy(digest, &text, sizeof text);
    digest[DOCS_DIGEST_BYTES - 1] = 1;
}

docs_opened docsbook_opened(uint8_t kind, uint8_t author_kind, const char *title) {
    docs_opened event = {.call = 1, .document = book.counts.all + 1, .project = DOCSBOOK_PROJECT, .person = DOCSBOOK_PERSON, .kind = kind,
                         .class = DOCS_FOR_TEAM, .author_kind = author_kind};
    while (title[event.title_bytes] != 0) event.title_bytes++;
    return event;
}

docs_version_set docsbook_version(uint32_t document, uint8_t author_kind, uint64_t text) {
    const docs_line *line = docs_book_line(&book, document);
    docs_version_set event = {.call = 1, .document = document, .bytes = DOCSBOOK_TEXT_BYTES, .person = DOCSBOOK_PERSON, .author_kind = author_kind,
                              .origin = DOCS_FROM_FOREIGN};
    event.base = line == NULL ? 0 : line->version;
    event.version = event.base + 1;
    docsbook_digest(event.digest, text);
    return event;
}

docs_state_set docsbook_state(uint32_t document, uint8_t state, uint8_t author_kind) {
    const docs_line *line = docs_book_line(&book, document);
    docs_state_set event = {.call = 1, .document = document, .version = 1, .person = DOCSBOOK_PERSON, .state = state, .before = DOCS_DRAFT,
                            .cause = DOCS_CAUSE_CALL, .author_kind = author_kind};
    if (line == NULL) return event;
    event.version = line->version;
    event.before = line->state;
    return event;
}

docs_linked docsbook_folder(uint32_t document, uint8_t made_by, const char *folder) {
    docs_linked event = {.document = document, .target_project = DOCSBOOK_PROJECT, .person = DOCSBOOK_PERSON, .relation = DOCS_DESCRIBES,
                         .target_kind = DOCS_TARGET_FOLDER, .is_on = 1, .made_by = made_by, .author_kind = DOCS_BY_USER};
    event.version = made_by == DOCS_MADE_BY_TEXT ? 1 : 0;
    while (folder[event.target_bytes] != 0) event.target_bytes++;
    return event;
}

docs_paper_agreed docsbook_paper(uint8_t kind, uint64_t item, uint64_t settled, const char *title) {
    docs_paper_agreed paper = {.settled = settled, .bytes = DOCSBOOK_TEXT_BYTES, .project = DOCSBOOK_PROJECT, .person = DOCSBOOK_PERSON, .place = 1,
                               .papers = 1, .kind = kind, .class = DOCS_FOR_TEAM, .author_kind = DOCS_BY_USER, .how = DOCS_HOW_APPROVED,
                               .origin = DOCS_FROM_FACTORY};
    if (item != NO_ITEM) {
        paper.item = (docs_item){.seq = item, .cluster = 1, .epoch = 1};
        paper.item_number = number_of(item);
    }
    if (kind == DOCS_PAPER_DECISION) {
        paper.ask = settled - 1;
        paper.how = DOCS_HOW_PERSON;
    } else {
        paper.paper = settled + 1;
    }
    docsbook_digest(paper.digest, settled);
    while (title[paper.title_bytes] != 0) paper.title_bytes++;
    return paper;
}

docs_paper_agreed docsbook_answer(uint64_t ask, uint64_t settled, uint8_t how, uint8_t author_kind) {
    docs_paper_agreed paper = docsbook_paper(DOCS_PAPER_DECISION, NO_ITEM, settled, "Mails");
    paper.ask = ask;
    paper.how = how;
    paper.author_kind = author_kind;
    if (how > DOCS_HOW_PERSON) paper.person = 0;
    return paper;
}

docs_folders_landed docsbook_landed(uint32_t commit, uint16_t folders, uint16_t folders_bytes) {
    docs_folders_landed event = {.project = DOCSBOOK_PROJECT, .folders = folders, .folders_bytes = folders_bytes, .id_bytes = DOCS_SHORT_ID_BYTES,
                                 .source = DOCS_LANDED_BY_PROGRAM};
    memcpy(event.commit, &commit, sizeof commit);
    return event;
}

uint32_t docsbook_write(uint8_t kind, uint8_t author_kind, const char *title) {
    docs_opened opened = docsbook_opened(kind, author_kind, title);
    docs_version_set version;
    if (docsbook_put(&docs_opened_entry, &opened, title) != DOCS_ALLOWED) return 0;
    version = docsbook_version(opened.document, author_kind, opened.document);
    return docsbook_put(&docs_version_set_entry, &version, NULL) == DOCS_ALLOWED ? opened.document : 0;
}

docs_answer docsbook_set(uint32_t document, uint8_t state, uint8_t author_kind) {
    docs_state_set event = docsbook_state(document, state, author_kind);
    return docsbook_put(&docs_state_set_entry, &event, NULL);
}

docs_answer docsbook_replace(uint32_t document, uint32_t by_document, uint8_t author_kind) {
    docs_state_set event = docsbook_state(document, DOCS_REPLACED, author_kind);
    event.by_document = by_document;
    return docsbook_put(&docs_state_set_entry, &event, NULL);
}

docs_answer docsbook_wait(uint8_t why) {
    static char title[DOCS_TITLE_MOST];
    const docs_paper_row *last = &book.last_paper;
    const docs_paper_agreed *paper = &last->paper;
    docs_paper_waits event = {.agreed = last->number, .item = paper->item, .settled = paper->settled, .ask = paper->ask, .paper = paper->paper,
                              .run = paper->run, .agreed_us = paper->agreed_us, .bytes = paper->bytes, .project = paper->project,
                              .item_number = paper->item_number, .person = paper->person, .title_bytes = paper->title_bytes, .place = paper->place,
                              .papers = paper->papers, .kind = paper->kind, .class = paper->class, .author_kind = paper->author_kind,
                              .how = paper->how, .variant = paper->variant, .origin = paper->origin, .why = why};
    memcpy(event.digest, paper->digest, sizeof event.digest);
    memcpy(title, last->title, sizeof title);
    return docsbook_put(&docs_paper_waits_entry, &event, title);
}

static const docs_paper_row *row_of(uint64_t agreed) {
    const docs_paper_row *row = docs_book_waits(&book, agreed - 1);
    return row != NULL && row->number == agreed ? row : &book.last_paper;
}

static docs_answer take_text(const docs_paper_row *row, uint32_t document) {
    const docs_paper_agreed *paper = &row->paper;
    docs_version_set version = {.agreed = row->number, .settled = paper->settled, .run = paper->run, .item = paper->item,
                                .written_us = docs_book_written_us(row), .document = document, .version = 1, .bytes = paper->bytes,
                                .item_number = paper->item_number, .person = paper->person, .author_kind = paper->author_kind, .how = paper->how,
                                .origin = paper->origin};
    memcpy(version.digest, paper->digest, sizeof version.digest);
    return docsbook_put(&docs_version_set_entry, &version, NULL);
}

static docs_answer open_for(const docs_paper_row *row) {
    static char title[DOCS_TITLE_MOST];
    const docs_paper_agreed *paper = &row->paper;
    docs_opened opened = {.item = paper->item, .agreed = row->number, .ask = paper->ask, .run = paper->run, .document = book.counts.all + 1,
                          .project = paper->project, .item_number = paper->item_number, .person = paper->person, .title_bytes = paper->title_bytes,
                          .kind = paper->kind, .class = paper->class, .author_kind = paper->author_kind};
    opened.kind++;
    memcpy(title, row->title, sizeof title);
    return docsbook_put(&docs_opened_entry, &opened, title);
}

docs_answer docsbook_take(uint64_t agreed) {
    const docs_paper_row *row = row_of(agreed);
    uint8_t author_kind = row->paper.author_kind;
    uint8_t cause = row->paper.how;
    docs_state_set state;
    docs_answer answer = open_for(row);
    if (answer == DOCS_ALLOWED) answer = take_text(row, book.counts.all);
    if (answer != DOCS_ALLOWED) return answer;
    cause++;
    state = docsbook_state(book.counts.all, DOCS_CURRENT, author_kind);
    state.settled = docs_book_sheet(&book, book.counts.all)->settled;
    state.cause = cause;
    return docsbook_put(&docs_state_set_entry, &state, NULL);
}

docs_answer docsbook_hand_over(const docs_paper_agreed *paper, const char *title) {
    docs_answer answer = docsbook_put(&docs_paper_agreed_entry, paper, title);
    return answer == DOCS_ALLOWED ? docsbook_take(last_number) : answer;
}

docs_answer docsbook_close(uint64_t item) {
    docs_item_closed event = {.item = {.seq = item, .cluster = 1, .epoch = 1}, .closed = 1, .item_number = number_of(item),
                              .project = DOCSBOOK_PROJECT, .how = DOCS_CLOSED_APPROVED};
    return docsbook_put(&docs_item_closed_entry, &event, NULL);
}

docs_answer docsbook_leave(uint32_t document, bool early) {
    const docs_slot *slot = docs_book_slot(&book, document);
    docs_left event = {.since_us = 1, .document = document, .why = DOCS_LEFT_REPLACED, .early = early ? 1 : 0};
    if (slot != NULL && slot->leaves_why != 0) {
        event.since_us = slot->leaves_us;
        event.why = slot->leaves_why;
    }
    return docsbook_put(&docs_left_entry, &event, NULL);
}
