#include <stddef.h>
#include <string.h>

#include "lib/ds/docsbook/src/docs_inner.h"

static const int64_t day_us = INT64_C(86400000000);

static uint64_t larger(uint64_t left, uint64_t right) {
    return left > right ? left : right;
}

static const docs_link *next_folder(const docs_book *book, uint32_t document, const docs_link *after) {
    const docs_link *link = docs_book_next_link(book, document, after);
    while (link != NULL && (link->relation != DOCS_DESCRIBES || link->target_kind != DOCS_TARGET_FOLDER)) {
        link = docs_book_next_link(book, document, link);
    }
    return link;
}

static const docs_link *same_folder(const docs_book *book, uint32_t document, const docs_link *folder) {
    ev_bytes wanted = docs_book_target(book, folder).text;
    const docs_link *link = next_folder(book, document, NULL);
    while (link != NULL && (link->project != folder->project || !docs_same_text(docs_book_target(book, link).text, wanted))) {
        link = next_folder(book, document, link);
    }
    return link;
}

static bool is_current_design(const docs_book *book, uint32_t document) {
    const docs_line *line = docs_book_line(book, document);
    return line != NULL && line->kind == DOCS_DESIGN && line->state == DOCS_CURRENT && docs_book_sheet(book, document) != NULL;
}

static bool a_design_waits(const docs_book *book, const docs_work *home) {
    for (uint32_t place = 0; book->counts.waiting != 0 && place < DOCS_BOOK_WAITING; place++) {
        const docs_paper_row *row = &book->waiting[place];
        docs_work work = docs_work_of(&row->paper.item, row->paper.item_number);
        if (row->paper.kind == DOCS_PAPER_DESIGN && docs_book_same_work(&work, home)) return true;
    }
    return false;
}

static bool is_other_file(const docs_book *book, uint32_t place, uint32_t newer) {
    const docs_slot *slot = &book->slots[place];
    const docs_sheet *sheet;
    if (slot->document == 0 || slot->document == newer) return false;
    sheet = docs_book_sheet(book, newer);
    return docs_book_same_work(&slot->home, &docs_book_slot(book, newer)->home) && book->sheets[place].paper == sheet->paper;
}

static bool two_files_name_it(const docs_book *book, uint32_t newer, const docs_link *folder) {
    for (uint32_t place = 0; place < book->counts.documents_end; place++) {
        uint32_t other = book->slots[place].document;
        if (is_other_file(book, place, newer) && is_current_design(book, other) && same_folder(book, other, folder) != NULL) return true;
    }
    return false;
}

static docs_way way_for_folder(const docs_book *book, uint32_t older, const docs_link *folder) {
    const docs_link *held = same_folder(book, older, folder);
    uint32_t newer = folder->document;
    uint64_t since = larger(docs_book_sheet(book, newer)->state_number, folder->since_number);
    if (held == NULL) return DOCS_WAY_OTHER_FOLDER;
    if (since < larger(docs_book_sheet(book, older)->state_number, held->since_number)) return DOCS_WAY_OLDER;
    return two_files_name_it(book, newer, folder) ? DOCS_WAY_TWO_FILES : DOCS_WAY_FREE;
}

static docs_way way_for_any_folder(const docs_book *book, uint32_t older, uint32_t newer) {
    const docs_link *folder = next_folder(book, newer, NULL);
    docs_way way = DOCS_WAY_OTHER_FOLDER;
    while (way != DOCS_WAY_FREE && folder != NULL) {
        docs_way found = way_for_folder(book, older, folder);
        if (found != DOCS_WAY_OTHER_FOLDER) way = found;
        folder = next_folder(book, newer, folder);
    }
    return way;
}

docs_way docs_book_gives_way(const docs_book *book, uint32_t older, uint32_t newer) {
    docs_way way;
    if (older == newer || !is_current_design(book, older) || !is_current_design(book, newer)) return DOCS_WAY_NO_DESIGN;
    way = way_for_any_folder(book, older, newer);
    if (way != DOCS_WAY_FREE) return way;
    if (docs_book_sheet(book, newer)->settled != 0 && docs_book_sheet(book, newer)->closed_us == 0) return DOCS_WAY_ITEM_OPEN;
    return a_design_waits(book, &docs_book_slot(book, newer)->home) ? DOCS_WAY_DESIGN_WAITS : DOCS_WAY_FREE;
}

static bool is_under(ev_bytes folder, ev_bytes upper) {
    if (upper.len > folder.len || memcmp(folder.bytes, upper.bytes, upper.len) != 0) return false;
    return folder.len == upper.len || folder.bytes[upper.len] == '/';
}

static bool touches(const docs_folders_landed *landed, ev_bytes folder, const docs_link *link, ev_bytes described) {
    if (link->project != landed->project) return false;
    if (folder.len == 0) return landed->joined != 0;
    return is_under(folder, described) || is_under(described, folder);
}

static bool describes(const docs_book *book, uint32_t document, ev_bytes folder) {
    const docs_link *link = next_folder(book, document, NULL);
    while (link != NULL && !touches(&book->last_landing.landed, folder, link, docs_book_target(book, link).text)) {
        link = next_folder(book, document, link);
    }
    return link != NULL;
}

static bool can_be_doubted(const docs_book *book, uint32_t document) {
    const docs_line *line = docs_book_line(book, document);
    const docs_sheet *sheet = docs_book_sheet(book, document);
    const docs_folders_landed *landed = &book->last_landing.landed;
    docs_work work = docs_work_of(&landed->item, landed->item_number);
    if (sheet == NULL || line->state != DOCS_CURRENT || sheet->folders == 0) return false;
    if (line->kind != DOCS_DESIGN && line->kind != DOCS_RUNBOOK) return false;
    return !docs_book_same_work(&sheet->newest_work, &work);
}

uint16_t docs_book_hit(const docs_book *book, uint32_t document) {
    const docs_landing *landing = &book->last_landing;
    ev_bytes list = {.bytes = landing->folders, .len = landing->landed.folders_bytes};
    ev_bytes folder;
    uint16_t place = 0;
    if (!can_be_doubted(book, document)) return 0;
    while (docs_folder_next(&list, &folder)) {
        place++;
        if (describes(book, document, folder)) return place;
    }
    return 0;
}

static void add_to_chain(docs_chain *chain, uint32_t document) {
    if (chain->count == DOCS_BOOK_CHAIN) {
        chain->more = true;
        return;
    }
    chain->documents[chain->count] = document;
    chain->count++;
}

void docs_book_replaced_by(const docs_book *book, uint32_t document, docs_chain *chain) {
    const docs_line *line = docs_book_line(book, document);
    *chain = (docs_chain){0};
    while (line != NULL && line->by_document != 0 && !chain->more) {
        add_to_chain(chain, line->by_document);
        line = docs_book_line(book, line->by_document);
    }
}

static void add_replaced(const docs_book *book, uint32_t by_document, docs_chain *chain) {
    for (uint32_t index = book->counts.all; index > 0 && !chain->more; index--) {
        if (book->lines[index - 1].by_document == by_document) add_to_chain(chain, index);
    }
}

void docs_book_replaces(const docs_book *book, uint32_t document, docs_chain *chain) {
    *chain = (docs_chain){0};
    if (docs_book_line(book, document) == NULL) return;
    add_replaced(book, document, chain);
    for (uint32_t index = 0; index < chain->count && !chain->more; index++) add_replaced(book, chain->documents[index], chain);
}

bool docs_has_stayed(int64_t since_us, int64_t now_us) {
    return since_us > 0 && now_us > since_us && now_us - since_us >= DOCS_BOOK_STAYS_DAYS * day_us;
}

bool docs_needs_a_place(const docs_book *book, uint32_t named) {
    uint32_t room = docs_room(book->limits.documents, DOCS_BOOK_DOCUMENTS);
    uint32_t held = book->counts.documents - named;
    return held >= room || room - held < book->counts.waiting_for_room;
}

static void set_reason(docs_slot *slot, uint8_t why, int64_t since_us) {
    slot->leaves_why = why;
    slot->leaves_us = why == 0 ? 0 : since_us;
}

void docs_renew_reason(docs_book *book, uint32_t document) {
    uint32_t place = docs_place(book, document);
    const docs_line *line = docs_book_line(book, document);
    const docs_sheet *sheet = &book->sheets[place];
    bool closed = sheet->closed_us != 0;
    if (line->state == DOCS_REPLACED) {
        set_reason(&book->slots[place], DOCS_LEFT_REPLACED, sheet->state_us);
    } else if (line->state == DOCS_WITHDRAWN) {
        set_reason(&book->slots[place], DOCS_LEFT_WITHDRAWN, sheet->state_us);
    } else if (closed && line->kind == DOCS_DECISION) {
        set_reason(&book->slots[place], DOCS_LEFT_DECISION, sheet->closed_us);
    } else if (closed && line->kind == DOCS_DESIGN && sheet->folders == 0) {
        set_reason(&book->slots[place], DOCS_LEFT_DESIGN, sheet->closed_us);
    } else {
        set_reason(&book->slots[place], 0, 0);
    }
}

static bool comes_before(const docs_slot *slot, int64_t since_us, uint32_t document) {
    return slot->leaves_us == since_us ? slot->document < document : slot->leaves_us < since_us;
}

static const docs_slot *next_leaver(const docs_book *book, const docs_leavers *leavers, bool now) {
    const docs_slot *best = NULL;
    const docs_slot last = {.leaves_us = leavers->next.since_us, .document = leavers->next.document};
    for (uint32_t place = 0; place < book->counts.documents_end; place++) {
        const docs_slot *slot = &book->slots[place];
        if (slot->leaves_why == 0 || (!now && !docs_has_stayed(slot->leaves_us, leavers->now_us))) continue;
        if (leavers->named != 0 && !comes_before(&last, slot->leaves_us, slot->document)) continue;
        if (best == NULL || comes_before(slot, best->leaves_us, best->document)) best = slot;
    }
    return best;
}

bool docs_book_leaver(const docs_book *book, docs_leavers *leavers) {
    const docs_slot *slot = next_leaver(book, leavers, docs_needs_a_place(book, leavers->named));
    if (slot == NULL) return false;
    leavers->next = (docs_left){.since_us = slot->leaves_us, .document = slot->document, .why = slot->leaves_why};
    if (!docs_has_stayed(slot->leaves_us, leavers->now_us)) leavers->next.early = 1;
    leavers->named++;
    return true;
}
