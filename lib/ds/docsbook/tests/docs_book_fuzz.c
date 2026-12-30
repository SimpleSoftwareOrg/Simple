#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/ds/docsbook/tests/docsbook_kit.h"

enum { STEP_BYTES = 4, STEPS = 48, SHADOWS = STEPS + 2, PLACES = 6, WAITS = 2, LINKS = 8, TARGET_BYTES = 128, SETTLED = 600, ROOM = 8448 };

enum { LOOK_AT_ALL_EVERY = 4096, KINDS = 6, STATES = 4, AUTHORS = 4, DOCUMENTS = 8, ITEMS = 3, QUESTIONS = 2 };

typedef struct docs_step {
    uint8_t what;
    uint8_t document;
    uint8_t other;
    uint8_t who;
} docs_step;

typedef bool (*docs_step_fn)(const docs_step *step);

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static const char *const names[] = {"lib", "lib/till", "docs", "a/longer/folder/name"};
static const docs_book nothing;
static docs_line shadow[SHADOWS];
static docs_counts counts_before;
static _Alignas(8) unsigned char raw[ROOM];
static uint64_t runs;
static uint8_t writer;

static void require(bool holds) {
    if (!holds) abort();
}

static uint8_t author_of(const docs_step *step) {
    writer = 1 + step->who % AUTHORS;
    return writer;
}

static bool put(const ev_entry *entry, const void *event, const char *text) {
    return docsbook_put(entry, event, text) == DOCS_ALLOWED;
}

static bool step_open(const docs_step *step) {
    docs_opened event = docsbook_opened(1 + step->other % KINDS, author_of(step), "Plan");
    event.item_number = step->document % ITEMS;
    return put(&docs_opened_entry, &event, "Plan");
}

static bool step_save(const docs_step *step) {
    docs_version_set event = docsbook_version(step->document % DOCUMENTS + 1, author_of(step), 1 + step->other % KINDS);
    event.item_number = step->other / KINDS % ITEMS;
    if (step->who >= STATES * AUTHORS) event.base += step->who % 2;
    event.version = event.base + 1;
    if (step->other >= DOCUMENTS * KINDS) event.brought_back = event.base / 2;
    return put(&docs_version_set_entry, &event, NULL);
}

static bool step_state(const docs_step *step) {
    docs_state_set event = docsbook_state(step->document % DOCUMENTS + 1, 1 + step->who / AUTHORS % STATES, author_of(step));
    if (event.state == DOCS_REPLACED) event.by_document = step->other % DOCUMENTS + 1;
    if (event.state == DOCS_REPLACED && step->other >= DOCUMENTS * KINDS) event.cause = DOCS_CAUSE_NEWER_DESIGN;
    return put(&docs_state_set_entry, &event, NULL);
}

static bool step_link(const docs_step *step) {
    const char *name = names[step->other % (sizeof names / sizeof names[0])];
    docs_linked event = docsbook_folder(step->document % DOCUMENTS + 1, 1 + step->who % 3, name);
    event.is_on = step->who / 3 % 2;
    return put(&docs_linked_entry, &event, name);
}

static bool step_change(const docs_step *step) {
    docs_changed event = {.document = step->document % DOCUMENTS + 1, .project = DOCSBOOK_PROJECT, .title_bytes = 4,
                          .kind = 1 + step->other % KINDS, .class = DOCS_FOR_TEAM, .author_kind = author_of(step), .said = DOCS_CHANGED_ALL};
    if (docs_book_sheet(docsbook_now(), event.document) == NULL) {
        event.title_bytes = 0;
        event.said = DOCS_CHANGED_KIND;
    }
    return put(&docs_changed_entry, &event, "Plan");
}

static bool step_agree(const docs_step *step) {
    uint64_t item = step->document % ITEMS;
    uint8_t kind = step->other % 2 == 0 && item != 0 ? DOCS_PAPER_DESIGN : DOCS_PAPER_DECISION;
    docs_paper_agreed paper = docsbook_paper(kind, item, SETTLED + step->other, "till");
    if (item == 0) paper.ask = 1 + step->other / 2 % QUESTIONS;
    paper.author_kind = 1 + step->who % 3;
    writer = paper.author_kind;
    return put(&docs_paper_agreed_entry, &paper, "till");
}

static bool step_take(const docs_step *step) {
    const docs_paper_row *first = docs_book_waits(docsbook_now(), 0);
    const docs_paper_row *row = first == NULL || step->who % 2 == 0 ? first : docs_book_waits(docsbook_now(), first->number);
    uint64_t agreed = step->other % 2 == 0 || row == NULL ? docsbook_now()->last_paper.number : row->number;
    uint32_t all = docsbook_now()->counts.all;
    row = agreed == docsbook_now()->last_paper.number ? &docsbook_now()->last_paper : row;
    writer = row->paper.author_kind;
    if (agreed == 0) return true;
    (void)docsbook_take(agreed);
    require(docsbook_now()->counts.all <= all + 1);
    require(docsbook_now()->counts.all == all || docs_book_line(docsbook_now(), all + 1)->version == 1);
    return true;
}

static bool step_wait(const docs_step *step) {
    return docsbook_wait(1 + step->other % 3) == DOCS_ALLOWED;
}

static bool step_close(const docs_step *step) {
    return docsbook_close(1 + step->document % ITEMS) == DOCS_ALLOWED;
}

static bool step_leave(const docs_step *step) {
    docs_leavers leavers = {.now_us = docsbook_time(DOCSBOOK_FIRST_DAY + step->other)};
    docsbook_day(DOCSBOOK_FIRST_DAY + step->other);
    if (step->who % 2 == 0) return docsbook_leave(step->document % DOCUMENTS + 1, step->who % 4 == 0) == DOCS_ALLOWED;
    if (docs_book_leaver(docsbook_now(), &leavers)) require(put(&docs_left_entry, &leavers.next, NULL));
    return true;
}

static bool step_land(const docs_step *step) {
    const char *name = names[step->other % (sizeof names / sizeof names[0])];
    docs_folders_landed event = docsbook_landed(1 + step->document, 1, 1);
    while (name[event.folders_bytes - 1] != 0) event.folders_bytes++;
    return put(&docs_folders_landed_entry, &event, name);
}

static bool step_doubt(const docs_step *step) {
    uint32_t document = step->document % DOCUMENTS + 1;
    const docs_line *line = docs_book_line(docsbook_now(), document);
    docs_doubted event = {.landed = docsbook_now()->last_landing.number, .document = document, .folder = docs_book_hit(docsbook_now(), document)};
    docs_checked sure = {.seen = step->other, .document = document, .author_kind = DOCS_BY_USER};
    if (line == NULL) return true;
    event.version = line->version;
    sure.version = line->version;
    return step->who % 2 == 0 ? put(&docs_doubted_entry, &event, NULL) : put(&docs_checked_entry, &sure, NULL);
}

static bool step_room(const docs_step *step) {
    docsbook_now()->limits.documents = step->other % 2 == 0 ? 1 : PLACES;
    return true;
}

static const docs_step_fn steps[] = {step_open, step_save,  step_state, step_link,  step_change, step_agree, step_take,
                                     step_wait, step_close, step_leave, step_land,  step_doubt,  step_save,  step_state, step_room};

static bool same_line(const docs_line *left, const docs_line *right) {
    return memcmp(left, right, sizeof *left) == 0;
}

static void check_line(uint32_t document) {
    const docs_line *line = docs_book_line(docsbook_now(), document);
    const docs_line *earlier = &shadow[document - 1];
    bool known = document <= counts_before.all;
    if (!known || same_line(line, earlier)) return;
    require(line->version == earlier->version || line->version == earlier->version + 1);
    require(line->version != earlier->version || memcmp(line->digest, earlier->digest, DOCS_DIGEST_BYTES) == 0);
    require(docs_line_has_mark(line) || !docs_line_has_mark(earlier));
    require(!docs_line_has_mark(earlier) || (earlier->kind != DOCS_DECISION && line->kind != DOCS_DECISION) || writer == DOCS_BY_OWNER);
}

static void check_circle(uint32_t document) {
    uint32_t steps_left = docsbook_now()->counts.all;
    uint32_t next = document;
    while (next != 0) {
        require(steps_left > 0);
        steps_left--;
        next = docs_book_line(docsbook_now(), next)->by_document;
    }
}

static bool is_a_name(ev_bytes text) {
    for (size_t index = 0; index < sizeof names / sizeof names[0]; index++) {
        if (strlen(names[index]) == text.len && memcmp(names[index], text.bytes, text.len) == 0) return true;
    }
    return false;
}

static uint32_t check_links(uint32_t document, uint32_t *links) {
    const docs_link *link = docs_book_next_link(docsbook_now(), document, NULL);
    uint32_t bytes = 0;
    while (link != NULL) {
        ev_bytes text = docs_book_target(docsbook_now(), link).text;
        require(link->document == document && link->makers != 0 && is_a_name(text));
        *links += 1;
        bytes += STEP_BYTES * 2 + text.len;
        link = docs_book_next_link(docsbook_now(), document, link);
    }
    return bytes;
}

static void check_counts(void) {
    const docs_book *book = docsbook_now();
    uint32_t documents = 0;
    uint32_t links = 0;
    uint32_t bytes = 0;
    for (uint32_t document = 1; document <= book->counts.all; document++) {
        documents += docs_book_sheet(book, document) == NULL ? 0 : 1;
        bytes += check_links(document, &links);
    }
    require(documents == book->counts.documents && documents <= PLACES);
    require(links == book->counts.links && links <= LINKS && book->counts.links_end <= LINKS);
    require(bytes == book->counts.target_bytes && book->counts.target_end <= TARGET_BYTES);
}

static void check_waiting(void) {
    const docs_book *book = docsbook_now();
    const docs_paper_row *row = docs_book_waits(book, 0);
    uint32_t waiting = 0;
    while (row != NULL) {
        waiting++;
        row = docs_book_waits(book, row->number);
    }
    require(waiting == book->counts.waiting && waiting <= WAITS && book->counts.waiting_for_room <= waiting);
}

static void check_answers(void) {
    const docs_book *book = docsbook_now();
    uint64_t settled[QUESTIONS] = {0};
    for (uint32_t document = 1; document <= book->counts.all; document++) {
        const docs_sheet *sheet = docs_book_sheet(book, document);
        if (sheet == NULL || sheet->ask == 0 || sheet->ask > QUESTIONS || sheet->settled == 0) continue;
        require(sheet->settled > settled[sheet->ask - 1] && docs_book_answer(book, sheet->ask) >= document);
        settled[sheet->ask - 1] = sheet->settled;
    }
}

static void take_step(const docs_step *step) {
    const docs_book *book = docsbook_now();
    counts_before = book->counts;
    writer = DOCS_BY_PROGRAM;
    memcpy(shadow, book->lines, sizeof shadow);
    if (!steps[step->what % (sizeof steps / sizeof steps[0])](step)) {
        counts_before.passed_over++;
        require(memcmp(&counts_before, &book->counts, sizeof counts_before) == 0 && memcmp(shadow, book->lines, sizeof shadow) == 0);
    }
    for (uint32_t document = 1; document <= book->counts.all; document++) {
        check_line(document);
        check_circle(document);
    }
    check_counts();
    check_waiting();
    check_answers();
}

static docs_record good_record(uint32_t which) {
    static const char folders[] = "lib\0docs";
    docs_opened opened = docsbook_opened(DOCS_PLAN, DOCS_BY_USER, "Plan");
    docs_linked linked = docsbook_folder(1, DOCS_MADE_BY_CALL, "lib/till");
    docs_folders_landed landed = docsbook_landed(1, 2, sizeof folders);
    if (which == 0) return docsbook_record(&docs_opened_entry, &opened, "Plan");
    if (which == 1) return docsbook_record(&docs_linked_entry, &linked, "lib/till");
    return docsbook_record(&docs_folders_landed_entry, &landed, folders);
}

static void read_changed(const uint8_t *data, size_t size) {
    docs_record record = good_record(data[0] % 3);
    ev_bytes text;
    unsigned char *start;
    record.bytes += data[1] % 4;
    record.bytes -= data[1] / 4 % 4;
    start = raw + (sizeof raw - record.bytes) / sizeof(uint64_t) * sizeof(uint64_t);
    memcpy(start, record.event, record.bytes);
    for (size_t place = 2; place + 2 <= size && place < STEP_BYTES * 2; place += 2) start[data[place] % record.bytes] = data[place + 1];
    if (!docs_event_fits(record.entry, start, record.bytes)) return;
    text = docs_event_text(record.entry, start, DOCS_FIRST_TEXT);
    require(text.bytes == start + record.entry->fixed_bytes && text.len == record.bytes - record.entry->fixed_bytes);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    docs_book *book = docsbook_reopen(PLACES);
    if (runs++ % LOOK_AT_ALL_EVERY == 0) {
        book->limits.documents = 0;
        require(memcmp(book, &nothing, sizeof *book) == 0);
    }
    book->limits = (docs_limits){.documents = PLACES, .links = LINKS, .target_bytes = TARGET_BYTES, .waiting = WAITS};
    for (size_t place = 0; place + STEP_BYTES <= size && place < (size_t)STEPS * STEP_BYTES; place += STEP_BYTES) {
        take_step(&(docs_step){data[place], data[place + 1], data[place + 2], data[place + 3]});
    }
    if (size >= 2) read_changed(data, size);
    return 0;
}
