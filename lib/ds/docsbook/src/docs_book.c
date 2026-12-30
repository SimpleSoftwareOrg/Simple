#include <stddef.h>
#include <string.h>

#include "lib/ds/docsbook/src/docs_inner.h"

enum { MARK = 8, PERCENT = 100 };

typedef docs_answer (*docs_check_fn)(const docs_book *book, const docs_record *wish);
typedef void (*docs_apply_fn)(docs_book *book, const docs_record *record);

typedef struct docs_rule {
    const ev_entry *entry;
    docs_check_fn check;
    docs_apply_fn fold;
} docs_rule;

static const docs_rule rules[] = {
    {&docs_opened_entry, docs_check_opened, docs_fold_opened},
    {&docs_version_set_entry, docs_check_version_set, docs_fold_version_set},
    {&docs_state_set_entry, docs_check_state_set, docs_fold_state_set},
    {&docs_linked_entry, docs_check_linked, docs_fold_linked},
    {&docs_checked_entry, docs_check_checked, docs_fold_checked},
    {&docs_doubted_entry, docs_check_doubted, docs_fold_doubted},
    {&docs_left_entry, docs_check_left, docs_fold_left},
    {&docs_paper_agreed_entry, docs_check_paper_agreed, docs_fold_paper_agreed},
    {&docs_paper_waits_entry, docs_check_paper_waits, docs_fold_paper_waits},
    {&docs_item_closed_entry, NULL, docs_fold_item_closed},
    {&docs_folders_landed_entry, docs_check_folders_landed, docs_fold_folders_landed},
    {&docs_refused_entry, docs_check_refused, docs_fold_refused},
    {&docs_version_wanted_entry, docs_check_version_wanted, NULL},
    {&docs_changed_entry, docs_check_changed, docs_fold_changed},
};

static const docs_rule *rule_of(const ev_entry *entry) {
    for (size_t index = 0; index < sizeof rules / sizeof rules[0]; index++) {
        if (rules[index].entry == entry) return &rules[index];
    }
    return NULL;
}

docs_answer docs_book_check(const docs_book *book, const docs_record *wish) {
    const docs_rule *rule = rule_of(wish->entry);
    if (!docs_event_fits(wish->entry, wish->event, wish->bytes)) return DOCS_FIELDS_CONTRADICT;
    return rule == NULL || rule->check == NULL ? DOCS_ALLOWED : rule->check(book, wish);
}

docs_answer docs_book_fold(docs_book *book, const docs_record *record) {
    const docs_rule *rule = rule_of(record->entry);
    docs_answer answer = docs_book_check(book, record);
    if (answer != DOCS_ALLOWED) {
        book->counts.passed_over++;
        return answer;
    }
    if (rule != NULL && rule->fold != NULL) rule->fold(book, record);
    return DOCS_ALLOWED;
}

uint32_t docs_room(uint32_t limit, uint32_t most) {
    return limit == 0 || limit > most ? most : limit;
}

bool docs_has_place(const docs_book *book) {
    return book->counts.documents < docs_room(book->limits.documents, DOCS_BOOK_DOCUMENTS);
}

uint32_t docs_place(const docs_book *book, uint32_t document) {
    if (document == 0 || document > book->counts.all || book->places[document - 1] == 0) return DOCS_NO_PLACE;
    return book->places[document - 1] - 1;
}

uint32_t docs_take_place(docs_book *book, uint32_t document) {
    uint32_t place = book->counts.documents_end;
    if (book->counts.documents_free != 0) {
        place = book->counts.documents_free - 1;
        book->counts.documents_free = book->sheets[place].first_link;
        book->sheets[place].first_link = 0;
    } else {
        book->counts.documents_end++;
    }
    book->counts.documents++;
    book->slots[place].document = document;
    book->places[document - 1] = place + 1;
    return place;
}

void docs_free_place(docs_book *book, uint32_t document) {
    uint32_t place = docs_place(book, document);
    memset(&book->slots[place], 0, sizeof book->slots[place]);
    memset(&book->sheets[place], 0, sizeof book->sheets[place]);
    book->sheets[place].first_link = book->counts.documents_free;
    book->counts.documents_free = place + 1;
    book->counts.documents--;
    book->places[document - 1] = 0;
}

const docs_line *docs_book_line(const docs_book *book, uint32_t document) {
    return document == 0 || document > book->counts.all ? NULL : &book->lines[document - 1];
}

bool docs_line_has_mark(const docs_line *line) {
    return (line->origin_and_mark & MARK) != 0;
}

uint8_t docs_line_origin(const docs_line *line) {
    return line->origin_and_mark % MARK;
}

const docs_slot *docs_book_slot(const docs_book *book, uint32_t document) {
    uint32_t place = docs_place(book, document);
    return place == DOCS_NO_PLACE ? NULL : &book->slots[place];
}

const docs_sheet *docs_book_sheet(const docs_book *book, uint32_t document) {
    uint32_t place = docs_place(book, document);
    return place == DOCS_NO_PLACE ? NULL : &book->sheets[place];
}

const docs_version_row *docs_book_version(const docs_book *book, uint32_t document, uint32_t version) {
    const docs_line *line = docs_book_line(book, document);
    const docs_sheet *sheet = docs_book_sheet(book, document);
    if (sheet == NULL || version == 0 || version > line->version || line->version - version >= DOCS_BOOK_VERSIONS) return NULL;
    return &sheet->versions[(version - 1) % DOCS_BOOK_VERSIONS];
}

docs_reason_is docs_book_reason(const docs_book *book, const docs_words *words, ev_bytes *text) {
    *text = (ev_bytes){0};
    if (words->bytes == 0) return DOCS_REASON_NONE;
    if (book->counts.reason_bytes - words->place > DOCS_BOOK_REASON_BYTES) return DOCS_REASON_IN_THE_LOG;
    *text = (ev_bytes){.bytes = book->reasons + words->place % DOCS_BOOK_REASON_BYTES, .len = words->bytes};
    return DOCS_REASON_HERE;
}

uint32_t docs_book_fill(const docs_book *book, uint32_t *fullest) {
    const docs_counts *counts = &book->counts;
    const docs_limits *limits = &book->limits;
    const uint32_t used[DOCS_TABLES] = {counts->documents, counts->all, counts->links, counts->target_bytes, counts->waiting};
    const uint32_t rooms[DOCS_TABLES] = {
        docs_room(limits->documents, DOCS_BOOK_DOCUMENTS), docs_room(limits->all, DOCS_BOOK_ALL), docs_room(limits->links, DOCS_BOOK_LINKS),
        docs_room(limits->target_bytes, DOCS_BOOK_TARGET_BYTES), docs_room(limits->waiting, DOCS_BOOK_WAITING)};
    uint32_t most = 0;
    *fullest = DOCS_TABLE_DOCUMENTS;
    for (uint32_t table = 0; table < DOCS_TABLES; table++) {
        uint32_t percent = used[table] * PERCENT / rooms[table];
        if (percent <= most) continue;
        most = percent;
        *fullest = table;
    }
    return most;
}
