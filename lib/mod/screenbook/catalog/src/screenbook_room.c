#include <string.h>

#include "lib/mod/screenbook/catalog/src/screenbook_inner.h"

static uint32_t free_place(const screenbook_book *book) {
    for (uint32_t place = 0; place < SCREENBOOK_VERSIONS; place++) {
        if (book->versions[place].number == 0) return place;
    }
    return SCREENBOOK_VERSIONS;
}

static bool is_older(const screenbook_book *book, uint32_t place, uint32_t number) {
    return place == SCREENBOOK_VERSIONS || number < book->versions[place].number;
}

static uint32_t oldest_try(const screenbook_book *book, uint32_t *tries) {
    uint32_t oldest = SCREENBOOK_VERSIONS;
    *tries = 0;
    for (uint32_t place = 0; place < SCREENBOOK_VERSIONS; place++) {
        const screenbook_version *version = &book->versions[place];
        if (version->number == 0 || version->kept) continue;
        (*tries)++;
        if (is_older(book, oldest, version->number)) oldest = place;
    }
    return oldest;
}

static uint32_t owner_when_past(const screenbook_book *book, const screenbook_version *version) {
    screenbook_name name = screenbook_name_of_version(version);
    if (version->number == 0 || !version->kept) return SCREENBOOK_DOCUMENTS;
    uint32_t place = screenbook_place_of(book, &name);
    if (place == SCREENBOOK_DOCUMENTS || book->documents[place].current == version->number) return SCREENBOOK_DOCUMENTS;
    return place;
}

static uint32_t past_of(const uint8_t *owners, uint32_t document) {
    uint32_t past = 0;
    for (uint32_t place = 0; place < SCREENBOOK_VERSIONS; place++) past += owners[place] == document ? 1 : 0;
    return past;
}

static uint32_t with_most(const uint8_t *owners) {
    uint32_t most = 0;
    uint32_t held = past_of(owners, 0);
    for (uint32_t document = 1; document < SCREENBOOK_DOCUMENTS; document++) {
        uint32_t past = past_of(owners, document);
        if (past <= held) continue;
        held = past;
        most = document;
    }
    return most;
}

static uint32_t oldest_past(const screenbook_book *book) {
    uint8_t owners[SCREENBOOK_VERSIONS];
    uint32_t oldest = SCREENBOOK_VERSIONS;
    for (uint32_t place = 0; place < SCREENBOOK_VERSIONS; place++) {
        owners[place] = owner_when_past(book, &book->versions[place]) & UINT8_MAX;
    }
    uint32_t most = with_most(owners);
    for (uint32_t place = 0; place < SCREENBOOK_VERSIONS; place++) {
        if (owners[place] == most && is_older(book, oldest, book->versions[place].number)) oldest = place;
    }
    return oldest;
}

void screenbook_clear(screenbook_book *book, uint32_t place) {
    book->versions[place] = (screenbook_version){0};
    memset(book->texts[place], 0, sizeof book->texts[place]);
}

uint32_t screenbook_room_for_kept(screenbook_book *book) {
    uint32_t place = free_place(book);
    if (place != SCREENBOOK_VERSIONS) return place;
    place = oldest_past(book);
    if (place != SCREENBOOK_VERSIONS) screenbook_clear(book, place);
    return place;
}

uint32_t screenbook_room_for_try(screenbook_book *book) {
    uint32_t tries;
    uint32_t oldest = oldest_try(book, &tries);
    if (tries < SCREENBOOK_TRIES || oldest == SCREENBOOK_VERSIONS) return screenbook_room_for_kept(book);
    screenbook_clear(book, oldest);
    return oldest;
}

static uint32_t longest_unused(const screenbook_book *book) {
    uint32_t longest = SCREENBOOK_DOCUMENTS;
    uint32_t count = screenbook_documents_in(book);
    for (uint32_t place = 0; place < count; place++) {
        const screenbook_document *document = &book->documents[place];
        if (document->current != 0) continue;
        if (longest == SCREENBOOK_DOCUMENTS || document->changed_seq < book->documents[longest].changed_seq) longest = place;
    }
    return longest;
}

bool screenbook_has_document_room(const screenbook_book *book) {
    return book->document_count < SCREENBOOK_DOCUMENTS || longest_unused(book) != SCREENBOOK_DOCUMENTS;
}

static void forget_versions(screenbook_book *book, const screenbook_name *name) {
    for (uint32_t place = 0; place < SCREENBOOK_VERSIONS; place++) {
        const screenbook_version *version = &book->versions[place];
        if (version->number != 0 && version->kept && screenbook_is_of(version, name)) screenbook_clear(book, place);
    }
}

static uint32_t new_place(screenbook_book *book) {
    if (book->document_count < SCREENBOOK_DOCUMENTS) return book->document_count++;
    uint32_t place = longest_unused(book);
    if (place == SCREENBOOK_DOCUMENTS) return place;
    screenbook_name old = screenbook_name_of(&book->documents[place]);
    forget_versions(book, &old);
    return place;
}

screenbook_document *screenbook_open_document(screenbook_book *book, const screenbook_name *name) {
    uint32_t place = screenbook_place_of(book, name);
    if (place != SCREENBOOK_DOCUMENTS) return &book->documents[place];
    place = new_place(book);
    if (place == SCREENBOOK_DOCUMENTS) return NULL;
    screenbook_document *document = &book->documents[place];
    *document = (screenbook_document){.whose = name->whose, .kind = name->kind, .name_bytes = name->name.len & UINT8_MAX};
    memcpy(document->name, name->name.ptr, document->name_bytes);
    return document;
}
