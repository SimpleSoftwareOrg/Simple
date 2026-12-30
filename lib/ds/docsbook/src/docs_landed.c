#include <stddef.h>
#include <string.h>

#include "lib/ds/docsbook/src/docs_inner.h"

void docs_take_doubt_away(docs_sheet *sheet) {
    sheet->doubt = 0;
    sheet->doubt_landed = 0;
    sheet->last_landed = 0;
    sheet->doubt_folder = 0;
}

void docs_fold_checked(docs_book *book, const docs_record *record) {
    const docs_checked *event = record->event;
    docs_sheet *sheet = &book->sheets[docs_place(book, event->document)];
    if (event->seen == 0 || event->seen >= sheet->last_landed) docs_take_doubt_away(sheet);
}

void docs_fold_doubted(docs_book *book, const docs_record *record) {
    const docs_doubted *event = record->event;
    docs_sheet *sheet = &book->sheets[docs_place(book, event->document)];
    sheet->doubt = record->number;
    sheet->doubt_landed = event->landed;
    sheet->last_landed = event->landed;
    sheet->doubt_folder = event->folder;
}

void docs_fold_folders_landed(docs_book *book, const docs_record *record) {
    const docs_folders_landed *event = record->event;
    ev_bytes folders = docs_event_text(record->entry, event, DOCS_FIRST_TEXT);
    docs_commit *known = &book->commits[book->counts.commits % DOCS_BOOK_COMMITS];
    book->counts.commits++;
    memcpy(known->commit, event->commit, sizeof known->commit);
    known->project = event->project;
    memset(&book->last_landing, 0, sizeof book->last_landing);
    book->last_landing.landed = *event;
    book->last_landing.number = record->number;
    memcpy(book->last_landing.folders, folders.bytes, folders.len);
    for (uint32_t place = 0; place < book->counts.documents_end; place++) {
        docs_sheet *sheet = &book->sheets[place];
        if (sheet->doubt != 0 && docs_book_hit(book, book->slots[place].document) != 0) sheet->last_landed = record->number;
    }
}
