#include "lib/mod/screenbook/catalog/src/screenbook_inner.h"

bool screenbook_split(ev_bytes tail, const screenbook_sizes *sizes, screenbook_parts *parts) {
    const char *bytes = (const char *)tail.bytes;
    uint32_t text_at = sizes->name + sizes->reason;
    *parts = (screenbook_parts){0};
    if (sizes->kind == 0 || sizes->kind > SCREENBOOK_KIND_LAST) return false;
    if (sizes->name == 0 || sizes->name > SCREENBOOK_NAME_BYTES || sizes->reason > SCREENBOOK_REASON_BYTES) return false;
    if (sizes->text > SCREENBOOK_TEXT_BYTES || tail.len != text_at + sizes->text) return false;
    parts->name = (core_str_t){.ptr = bytes, .len = sizes->name};
    parts->reason = (core_str_t){.ptr = bytes + sizes->name, .len = sizes->reason};
    parts->text = (core_str_t){.ptr = bytes + text_at, .len = sizes->text};
    return true;
}

screenbook_answer screenbook_may_try(const screenbook_book *book, const screenbook_tried *event, ev_bytes tail) {
    screenbook_sizes sizes = {event->name_bytes, event->reason_bytes, event->text_bytes, event->kind};
    screenbook_parts parts;
    if (!screenbook_split(tail, &sizes, &parts)) return SCREENBOOK_NO_NAME;
    if (parts.text.len == 0) return SCREENBOOK_NO_TEXT;
    if (event->number <= book->last_number) return SCREENBOOK_NO_NUMBER;
    return screenbook_try_has_room(book, event->text_bytes) ? SCREENBOOK_TAKEN : SCREENBOOK_NO_ROOM;
}

static screenbook_answer may_stand(const screenbook_book *book, const screenbook_kept *event, const screenbook_name *name) {
    const screenbook_document *document = screenbook_document_of(book, name);
    uint32_t version = screenbook_version_place(book, event->number);
    uint32_t current = document == NULL ? 0 : document->current;
    if (event->number == 0) return SCREENBOOK_NO_NUMBER;
    if (event->seen != current) return SCREENBOOK_NOT_NEWEST;
    if (event->number == current) return SCREENBOOK_STANDS_ALREADY;
    if (version != SCREENBOOK_VERSIONS && !screenbook_is_of(&book->versions[version], name)) return SCREENBOOK_OTHER_DOCUMENT;
    if (!screenbook_may_open(book, name)) return SCREENBOOK_FULL;
    return screenbook_kept_has_room(book, version, event->text_bytes) ? SCREENBOOK_TAKEN : SCREENBOOK_NO_ROOM;
}

screenbook_answer screenbook_may_keep(const screenbook_book *book, const screenbook_kept *event, ev_bytes tail) {
    screenbook_sizes sizes = {event->name_bytes, event->reason_bytes, event->text_bytes, event->kind};
    screenbook_parts parts;
    if (!screenbook_split(tail, &sizes, &parts)) return SCREENBOOK_NO_NAME;
    if (parts.text.len == 0) return SCREENBOOK_NO_TEXT;
    return may_stand(book, event, &(screenbook_name){.name = parts.name, .whose = event->whose, .kind = event->kind});
}

static screenbook_answer may_leave_earlier(const screenbook_book *book, uint32_t number, const screenbook_name *name) {
    uint32_t place = screenbook_version_place(book, number);
    const screenbook_document *document = screenbook_document_of(book, name);
    if (place == SCREENBOOK_VERSIONS || !book->versions[place].kept) return SCREENBOOK_NOT_THERE;
    if (!screenbook_is_of(&book->versions[place], name)) return SCREENBOOK_OTHER_DOCUMENT;
    return document != NULL && document->current == number ? SCREENBOOK_STANDS_ALREADY : SCREENBOOK_TAKEN;
}

static screenbook_answer may_leave_try(const screenbook_book *book, uint32_t number, const screenbook_name *name) {
    uint32_t place = screenbook_version_place(book, number);
    if (place == SCREENBOOK_VERSIONS || book->versions[place].kept) return SCREENBOOK_NOT_THERE;
    return screenbook_is_of(&book->versions[place], name) ? SCREENBOOK_TAKEN : SCREENBOOK_OTHER_DOCUMENT;
}

screenbook_answer screenbook_may_drop(const screenbook_book *book, const screenbook_dropped *event, ev_bytes tail) {
    screenbook_sizes sizes = {event->name_bytes, event->reason_bytes, 0, event->kind};
    screenbook_parts parts;
    if (!screenbook_split(tail, &sizes, &parts)) return SCREENBOOK_NO_NAME;
    screenbook_name name = {.name = parts.name, .whose = event->whose, .kind = event->kind};
    if (event->what == SCREENBOOK_DROPPED_TRY) return may_leave_try(book, event->number, &name);
    if (event->what == SCREENBOOK_DROPPED_EARLIER) return may_leave_earlier(book, event->number, &name);
    const screenbook_document *document = screenbook_document_of(book, &name);
    if (document == NULL || document->current == 0) return SCREENBOOK_NOT_THERE;
    return document->current == event->number ? SCREENBOOK_TAKEN : SCREENBOOK_NOT_NEWEST;
}
