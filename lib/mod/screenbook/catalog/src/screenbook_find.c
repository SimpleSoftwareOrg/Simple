#include "lib/mod/screenbook/catalog/src/screenbook_inner.h"

const char screenbook_state_name[] = "screenbook.book";

static core_str_t text_in(const char *bytes, uint32_t length, uint32_t most) {
    return (core_str_t){.ptr = bytes, .len = length < most ? length : most};
}

uint32_t screenbook_documents_in(const screenbook_book *book) {
    return book->document_count < SCREENBOOK_DOCUMENTS ? book->document_count : SCREENBOOK_DOCUMENTS;
}

screenbook_name screenbook_name_of(const screenbook_document *document) {
    return (screenbook_name){.name = text_in(document->name, document->name_bytes, SCREENBOOK_NAME_BYTES),
                             .whose = document->whose, .kind = document->kind};
}

screenbook_name screenbook_name_of_version(const screenbook_version *version) {
    return (screenbook_name){.name = text_in(version->name, version->name_bytes, SCREENBOOK_NAME_BYTES),
                             .whose = version->whose, .kind = version->kind};
}

static bool same_name(const screenbook_name *one, const screenbook_name *other) {
    return one->kind == other->kind && one->whose == other->whose && core_str_eq(one->name, other->name);
}

bool screenbook_is_of(const screenbook_version *version, const screenbook_name *name) {
    screenbook_name own = screenbook_name_of_version(version);
    return same_name(&own, name);
}

uint32_t screenbook_place_of(const screenbook_book *book, const screenbook_name *name) {
    uint32_t count = screenbook_documents_in(book);
    for (uint32_t place = 0; place < count; place++) {
        screenbook_name own = screenbook_name_of(&book->documents[place]);
        if (same_name(&own, name)) return place;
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

const screenbook_document *screenbook_document_of(const screenbook_book *book, const screenbook_name *name) {
    uint32_t place = book == NULL ? SCREENBOOK_DOCUMENTS : screenbook_place_of(book, name);
    return place == SCREENBOOK_DOCUMENTS ? NULL : &book->documents[place];
}

core_str_t screenbook_text_of(const screenbook_book *book, const screenbook_version *version) {
    uint32_t used = book->store_used < SCREENBOOK_STORE_BYTES ? book->store_used : SCREENBOOK_STORE_BYTES;
    if (version->text_at > used || version->text_bytes > used - version->text_at) return (core_str_t){0};
    return (core_str_t){.ptr = book->store + version->text_at, .len = version->text_bytes};
}

static screenbook_found found_at(const screenbook_book *book, uint32_t place) {
    const screenbook_version *version = &book->versions[place];
    return (screenbook_found){.version = version, .number = version->number,
                              .name = text_in(version->name, version->name_bytes, SCREENBOOK_NAME_BYTES),
                              .text = screenbook_text_of(book, version),
                              .reason = text_in(version->reason, version->reason_bytes, SCREENBOOK_REASON_BYTES)};
}

bool screenbook_a_version(const screenbook_book *book, uint32_t number, screenbook_found *found) {
    uint32_t place = book == NULL ? SCREENBOOK_VERSIONS : screenbook_version_place(book, number);
    *found = (screenbook_found){0};
    if (place == SCREENBOOK_VERSIONS) return false;
    *found = found_at(book, place);
    return true;
}

bool screenbook_now(const screenbook_book *book, const screenbook_name *name, screenbook_found *found) {
    const screenbook_document *document = screenbook_document_of(book, name);
    return screenbook_a_version(book, document == NULL ? 0 : document->current, found);
}

bool screenbook_a_try(const screenbook_book *book, uint32_t number, const screenbook_asker *asker, screenbook_found *found) {
    bool there = screenbook_a_version(book, number, found) && !found->version->kept;
    if (there && (asker->owner || (asker->person != 0 && asker->person == found->version->person))) return true;
    *found = (screenbook_found){0};
    return false;
}

uint64_t screenbook_changes(const screenbook_book *book) {
    return book == NULL ? 0 : book->changes;
}

uint32_t screenbook_names(const screenbook_book *book, uint8_t kind, core_str_t *names, uint32_t room) {
    uint32_t count = book == NULL ? 0 : screenbook_documents_in(book);
    uint32_t found = 0;
    for (uint32_t place = 0; place < count && found < room; place++) {
        const screenbook_document *document = &book->documents[place];
        if (document->kind != kind || document->whose != SCREENBOOK_THE_CLUB || document->current == 0) continue;
        names[found] = screenbook_name_of(document).name;
        found++;
    }
    return found;
}

uint32_t screenbook_steps_held(const screenbook_document *document) {
    return document->step_count < SCREENBOOK_STEPS ? document->step_count : SCREENBOOK_STEPS;
}

uint32_t screenbook_next_number(const screenbook_book *book) {
    return book->last_number == UINT32_MAX ? 0 : book->last_number + 1;
}

static uint32_t newest_below(const screenbook_book *book, const screenbook_name *name, uint32_t limit) {
    uint32_t newest = 0;
    for (uint32_t place = 0; place < SCREENBOOK_VERSIONS; place++) {
        const screenbook_version *version = &book->versions[place];
        if (!version->kept || version->number >= limit || version->number <= newest) continue;
        if (screenbook_is_of(version, name)) newest = version->number;
    }
    return newest;
}

uint32_t screenbook_before(const screenbook_book *book, const screenbook_name *name) {
    const screenbook_document *document = screenbook_document_of(book, name);
    if (document == NULL) return 0;
    if (document->current != 0) return newest_below(book, name, document->current);
    uint32_t last = document->steps[0].before;
    return screenbook_version_place(book, last) == SCREENBOOK_VERSIONS ? 0 : last;
}
