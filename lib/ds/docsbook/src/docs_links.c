#include <stddef.h>
#include <string.h>

#include "lib/ds/docsbook/src/docs_inner.h"

enum { BLOCK_BYTES = 8 };

typedef struct docs_block {
    uint32_t link;
    uint32_t bytes;
} docs_block;

_Static_assert(sizeof(docs_block) == BLOCK_BYTES, "the head of a target text is 8 bytes");

static uint32_t digest_bytes(uint8_t target_kind) {
    return target_kind == DOCS_TARGET_PAGES ? DOCS_DIGEST_BYTES : 0;
}

static uint32_t target_room(const docs_book *book) {
    return docs_room(book->limits.target_bytes, DOCS_BOOK_TARGET_BYTES);
}

static uint32_t block_bytes(uint8_t target_kind, uint32_t text_bytes) {
    return text_bytes == 0 ? 0 : BLOCK_BYTES + digest_bytes(target_kind) + text_bytes;
}

docs_target docs_book_target(const docs_book *book, const docs_link *link) {
    const unsigned char *place = book->targets + link->text_place;
    docs_target target = {0};
    if (link->text_bytes == 0) return target;
    if (link->target_kind == DOCS_TARGET_PAGES) target.digest = place;
    target.text = (ev_bytes){.bytes = place + digest_bytes(link->target_kind), .len = link->text_bytes};
    return target;
}

static bool same_target(const docs_book *book, const docs_link *link, const docs_linked *event) {
    docs_work held = docs_work_of(&link->item, link->number);
    docs_work wanted = docs_work_of(&event->target_item, event->target_number);
    docs_target target = docs_book_target(book, link);
    if (link->relation != event->relation || link->target_kind != event->target_kind) return false;
    switch (event->target_kind) {
    case DOCS_TARGET_DOCUMENT: return link->number == event->target_number && link->version == event->target_version;
    case DOCS_TARGET_ITEM: return docs_book_same_work(&held, &wanted);
    case DOCS_TARGET_PAGES: return docs_same_digest(target.digest, event->target_digest);
    default:
        return link->project == event->target_project && docs_same_text(target.text, docs_event_text(&docs_linked_entry, event, DOCS_FIRST_TEXT));
    }
}

uint32_t docs_find_link(const docs_book *book, const docs_linked *event) {
    const docs_sheet *sheet = docs_book_sheet(book, event->document);
    uint32_t next = sheet == NULL ? 0 : sheet->first_link;
    while (next != 0) {
        if (same_target(book, &book->links[next - 1], event)) return next - 1;
        next = book->links[next - 1].next;
    }
    return DOCS_NO_PLACE;
}

const docs_link *docs_book_next_link(const docs_book *book, uint32_t document, const docs_link *after) {
    const docs_sheet *sheet = docs_book_sheet(book, document);
    uint32_t next = 0;
    if (sheet != NULL) next = after == NULL ? sheet->first_link : after->next;
    return next == 0 ? NULL : &book->links[next - 1];
}

bool docs_has_target_room(const docs_book *book, const docs_linked *event) {
    uint32_t room = target_room(book);
    return book->counts.target_bytes <= room && block_bytes(event->target_kind, event->target_bytes) <= room - book->counts.target_bytes;
}

static void close_gaps(docs_book *book) {
    uint32_t from = 0;
    uint32_t into = 0;
    while (from < book->counts.target_end) {
        docs_block block;
        memcpy(&block, book->targets + from, sizeof block);
        if (block.link != 0) {
            memmove(book->targets + into, book->targets + from, block.bytes);
            book->links[block.link - 1].text_place = into + BLOCK_BYTES;
            into += block.bytes;
        }
        from += block.bytes;
    }
    memset(book->targets + into, 0, book->counts.target_end - into);
    book->counts.target_end = into;
}

static void put_target(docs_book *book, uint32_t place, const docs_linked *event) {
    ev_bytes text = docs_event_text(&docs_linked_entry, event, DOCS_FIRST_TEXT);
    uint32_t digest = digest_bytes(event->target_kind);
    docs_block block = {.link = place + 1, .bytes = block_bytes(event->target_kind, event->target_bytes)};
    unsigned char *target;
    if (text.len == 0) return;
    if (book->counts.target_end + block.bytes > target_room(book)) close_gaps(book);
    target = book->targets + book->counts.target_end;
    memcpy(target, &block, sizeof block);
    memcpy(target + sizeof block, event->target_digest, digest);
    memcpy(target + sizeof block + digest, text.bytes, text.len);
    book->links[place].text_place = book->counts.target_end + BLOCK_BYTES;
    book->links[place].text_bytes = event->target_bytes;
    book->counts.target_end += block.bytes;
    book->counts.target_bytes += block.bytes;
}

static uint32_t take_link(docs_book *book) {
    uint32_t place = book->counts.links_free;
    book->counts.links++;
    if (place == 0) return book->counts.links_end++;
    book->counts.links_free = book->links[place - 1].next;
    return place - 1;
}

static bool names_a_folder(const docs_link *link) {
    return link->relation == DOCS_DESCRIBES && link->target_kind == DOCS_TARGET_FOLDER;
}

void docs_add_link(docs_book *book, const docs_record *record) {
    const docs_linked *event = record->event;
    docs_sheet *sheet = &book->sheets[docs_place(book, event->document)];
    uint32_t place = take_link(book);
    docs_link link = {.since_number = record->number, .item = event->target_item, .number = event->target_number,
                      .version = event->target_version, .project = event->target_project, .next = sheet->first_link,
                      .document = event->document, .relation = event->relation, .target_kind = event->target_kind};
    link.makers |= 1u << event->made_by;
    book->links[place] = link;
    sheet->first_link = place + 1;
    if (names_a_folder(&link)) sheet->folders++;
    put_target(book, place, event);
}

static void unchain(docs_book *book, docs_sheet *sheet, uint32_t place) {
    uint32_t next = sheet->first_link;
    if (next == place + 1) {
        sheet->first_link = book->links[place].next;
        return;
    }
    while (next != 0 && book->links[next - 1].next != place + 1) next = book->links[next - 1].next;
    if (next != 0) book->links[next - 1].next = book->links[place].next;
}

void docs_drop_link(docs_book *book, uint32_t place) {
    docs_link *link = &book->links[place];
    docs_sheet *sheet = &book->sheets[docs_place(book, link->document)];
    docs_block block = {.bytes = block_bytes(link->target_kind, link->text_bytes)};
    if (block.bytes != 0) memcpy(book->targets + link->text_place - sizeof block, &block, sizeof block);
    book->counts.target_bytes -= block.bytes;
    if (names_a_folder(link)) sheet->folders--;
    unchain(book, sheet, place);
    memset(link, 0, sizeof *link);
    link->next = book->counts.links_free;
    book->counts.links_free = place + 1;
    book->counts.links--;
}
