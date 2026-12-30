#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/mod/screenbook/catalog/src/screenbook_inner.h"

uint32_t screenbook_free_place(const screenbook_book *book) {
    for (uint32_t place = 0; place < SCREENBOOK_VERSIONS; place++) {
        if (book->versions[place].number == 0) return place;
    }
    return SCREENBOOK_VERSIONS;
}

static bool store_takes(const screenbook_book *book, uint32_t leaving, uint32_t coming) {
    uint32_t used = book->store_used - leaving;
    return coming <= SCREENBOOK_STORE_BYTES - used;
}

uint32_t screenbook_try_that_leaves(const screenbook_book *book) {
    uint32_t oldest = 0;
    uint32_t tries = 0;
    for (uint32_t place = 0; place < SCREENBOOK_VERSIONS; place++) {
        const screenbook_version *version = &book->versions[place];
        if (version->number == 0 || version->kept) continue;
        tries++;
        if (oldest == 0 || version->number < oldest) oldest = version->number;
    }
    return tries < SCREENBOOK_TRIES ? 0 : oldest;
}

bool screenbook_try_has_room(const screenbook_book *book, uint32_t text_bytes) {
    uint32_t leaving = screenbook_version_place(book, screenbook_try_that_leaves(book));
    if (leaving != SCREENBOOK_VERSIONS) return store_takes(book, book->versions[leaving].text_bytes, text_bytes);
    return screenbook_free_place(book) != SCREENBOOK_VERSIONS && store_takes(book, 0, text_bytes);
}

bool screenbook_kept_has_room(const screenbook_book *book, uint32_t place, uint32_t text_bytes) {
    if (place != SCREENBOOK_VERSIONS) return store_takes(book, book->versions[place].text_bytes, text_bytes);
    return screenbook_free_place(book) != SCREENBOOK_VERSIONS && store_takes(book, 0, text_bytes);
}

static bool stands(const screenbook_book *book, const screenbook_version *version) {
    screenbook_name name = screenbook_name_of_version(version);
    const screenbook_document *document = screenbook_document_of(book, &name);
    return version->kept && document != NULL && document->current == version->number;
}

uint32_t screenbook_oldest_in_wait(const screenbook_book *book, uint32_t above) {
    uint32_t oldest = 0;
    for (uint32_t place = 0; place < SCREENBOOK_VERSIONS; place++) {
        const screenbook_version *version = &book->versions[place];
        if (version->number <= above || (oldest != 0 && version->number >= oldest)) continue;
        if (!stands(book, version)) oldest = version->number;
    }
    return oldest;
}

void screenbook_clear(screenbook_book *book, uint32_t place) {
    const uint32_t start = book->versions[place].text_at;
    const uint32_t length = book->versions[place].text_bytes;
    char *hole = book->store + start;
    memset(&book->versions[place], 0, sizeof book->versions[place]);
    if (length == 0) return;
    memmove(hole, hole + length, book->store_used - start - length);
    book->store_used -= length;
    memset(book->store + book->store_used, 0, length);
    for (uint32_t other = 0; other < SCREENBOOK_VERSIONS; other++) {
        if (book->versions[other].text_at > start) book->versions[other].text_at -= length;
    }
}

static bool holds_nothing(const screenbook_book *book, const screenbook_document *document) {
    screenbook_name name = screenbook_name_of(document);
    if (document->current != 0) return false;
    for (uint32_t place = 0; place < SCREENBOOK_VERSIONS; place++) {
        const screenbook_version *version = &book->versions[place];
        if (version->number != 0 && version->kept && screenbook_is_of(version, &name)) return false;
    }
    return true;
}

static uint32_t longest_unused(const screenbook_book *book) {
    uint32_t longest = SCREENBOOK_DOCUMENTS;
    uint32_t count = screenbook_documents_in(book);
    for (uint32_t place = 0; place < count; place++) {
        const screenbook_document *document = &book->documents[place];
        if (longest != SCREENBOOK_DOCUMENTS && document->changed_seq >= book->documents[longest].changed_seq) continue;
        if (holds_nothing(book, document)) longest = place;
    }
    return longest;
}

bool screenbook_may_open(const screenbook_book *book, const screenbook_name *name) {
    if (screenbook_document_of(book, name) != NULL || book->document_count < SCREENBOOK_DOCUMENTS) return true;
    return longest_unused(book) != SCREENBOOK_DOCUMENTS;
}

static uint32_t place_for_one_more(screenbook_book *book) {
    uint32_t place = book->document_count;
    if (place >= SCREENBOOK_DOCUMENTS) return longest_unused(book);
    book->document_count++;
    return place;
}

screenbook_document *screenbook_open_document(screenbook_book *book, const screenbook_name *name) {
    uint32_t place = screenbook_place_of(book, name);
    if (place != SCREENBOOK_DOCUMENTS) return &book->documents[place];
    place = place_for_one_more(book);
    if (place == SCREENBOOK_DOCUMENTS) return NULL;
    screenbook_document *document = &book->documents[place];
    *document = (screenbook_document){.whose = name->whose, .kind = name->kind,
                                      .name_bytes = core_at_most_u8(name->name.len, SCREENBOOK_NAME_BYTES)};
    memcpy(document->name, name->name.ptr, document->name_bytes);
    return document;
}
