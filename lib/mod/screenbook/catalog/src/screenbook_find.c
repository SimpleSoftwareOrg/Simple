#include "lib/mod/screenbook/catalog/src/screenbook_inner.h"

static core_str_t text_in(const char *bytes, uint32_t length, uint32_t most) {
    return (core_str_t){.ptr = bytes, .len = length < most ? length : most};
}

static uint32_t documents_in(const screenbook_book *book) {
    return book->document_count < SCREENBOOK_DOCUMENTS ? book->document_count : SCREENBOOK_DOCUMENTS;
}

static core_str_t name_of(const screenbook_document *document) {
    return text_in(document->name, document->name_bytes, SCREENBOOK_NAME_BYTES);
}

uint32_t screenbook_place_of(const screenbook_book *book, const screenbook_name *name) {
    uint32_t count = documents_in(book);
    for (uint32_t place = 0; place < count; place++) {
        const screenbook_document *document = &book->documents[place];
        if (document->kind != name->kind || document->whose != name->whose) continue;
        if (core_str_eq(name_of(document), name->name)) return place;
    }
    return SCREENBOOK_DOCUMENTS;
}

uint32_t screenbook_version_place(const screenbook_book *book, uint32_t number) {
    if (number == 0) return SCREENBOOK_VERSIONS;
    for (uint32_t place = 0; place < SCREENBOOK_VERSIONS; place++) {
        if (book->versions[place].number == number) return place;
    }
    return SCREENBOOK_VERSIONS;
}

screenbook_found screenbook_found_at(const screenbook_book *book, uint32_t place) {
    const screenbook_version *version = &book->versions[place];
    return (screenbook_found){
        .version = version,
        .number = version->number,
        .name = text_in(version->name, version->name_bytes, SCREENBOOK_NAME_BYTES),
        .text = text_in(book->texts[place], version->text_bytes, SCREENBOOK_TEXT_BYTES),
        .reason = text_in(version->reason, version->reason_bytes, SCREENBOOK_REASON_BYTES)};
}

bool screenbook_now(const screenbook_book *book, const screenbook_name *name, screenbook_found *found) {
    uint32_t document = book == NULL ? SCREENBOOK_DOCUMENTS : screenbook_place_of(book, name);
    *found = (screenbook_found){0};
    if (document == SCREENBOOK_DOCUMENTS) return false;
    uint32_t place = screenbook_version_place(book, book->documents[document].current);
    if (place == SCREENBOOK_VERSIONS) return false;
    *found = screenbook_found_at(book, place);
    return true;
}

bool screenbook_a_try(const screenbook_book *book, uint32_t number, const screenbook_asker *asker, screenbook_found *found) {
    uint32_t place = book == NULL ? SCREENBOOK_VERSIONS : screenbook_version_place(book, number);
    *found = (screenbook_found){0};
    if (place == SCREENBOOK_VERSIONS || book->versions[place].kept) return false;
    if (!asker->owner && (asker->person == 0 || asker->person != book->versions[place].person)) return false;
    *found = screenbook_found_at(book, place);
    return true;
}

uint64_t screenbook_changes(const screenbook_book *book) {
    return book == NULL ? 0 : book->changes;
}

uint32_t screenbook_names(const screenbook_book *book, uint8_t kind, core_str_t *names, uint32_t room) {
    uint32_t count = book == NULL ? 0 : documents_in(book);
    uint32_t found = 0;
    for (uint32_t place = 0; place < count && found < room; place++) {
        const screenbook_document *document = &book->documents[place];
        if (document->kind != kind || document->whose != SCREENBOOK_THE_CLUB || document->current == 0) continue;
        names[found++] = name_of(document);
    }
    return found;
}
