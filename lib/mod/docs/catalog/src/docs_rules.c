#include "lib/mod/docs/catalog/src/docs_rules.h"

#include <stddef.h>
#include <string.h>

enum { HAS_NUMBER = 1, HAS_KEY = 2, HAS_PROJECT = 4, HAS_TEXT = 8, HAS_DIGEST = 16 };

bool docs_key_is_whole(const docs_item *item) {
    return (item->seq != 0) == (item->cluster != 0) && (item->seq != 0) == (item->epoch != 0);
}

bool docs_why_fits(uint8_t seal, uint16_t bytes) {
    if (seal == 0) return bytes <= DOCS_WHY_PLAIN_MOST;
    return bytes > DOCS_SEAL_ADDS && bytes <= DOCS_WHY_MOST;
}

bool docs_source_fits(const docs_source *source) {
    if ((source->part != 0) != (source->parts != 0) || source->part > source->parts) return false;
    return source->part == 0 || docs_digest_is_there(source->digest);
}

bool docs_moved_in_fits(uint8_t moved_in, uint8_t source_author, uint8_t origin) {
    if (moved_in == 0) return source_author == 0;
    return origin == DOCS_FROM_FOREIGN;
}

bool docs_folder_fits(ev_bytes folder) {
    if (folder.len == 0) return true;
    return folder.bytes[0] != '/' && folder.bytes[folder.len - 1] != '/' && memchr(folder.bytes, 0, folder.len) == NULL;
}

static bool names_a_new_one(const docs_text_wanted *event) {
    return event->base == 0 && event->project != 0 && event->kind != 0 && event->class != 0 && event->title_bytes != 0;
}

static bool names_an_old_one(const docs_text_wanted *event) {
    return event->base != 0 && event->project == 0 && event->kind == 0 && event->class == 0 && event->title_bytes == 0;
}

bool docs_text_wanted_fits(const docs_text_wanted *event) {
    docs_source source = {.digest = event->source_digest, .part = event->source_part, .parts = event->source_parts};
    if (event->document == 0 ? !names_a_new_one(event) : !names_an_old_one(event)) return false;
    if ((event->way == DOCS_WAY_LAID_DOWN) != docs_digest_is_there(event->digest)) return false;
    return docs_key_is_whole(&event->item) && docs_source_fits(&source) && docs_why_fits(event->why_seal, event->why_bytes) &&
           docs_moved_in_fits(event->moved_in, event->source_author, event->origin);
}

bool docs_text_taken_fits(const docs_text_taken *event) {
    return docs_digest_is_there(event->digest) && (event->result == DOCS_TAKEN) == (event->bytes != 0);
}

static bool who_agreed_fits(const docs_paper_agreed *paper) {
    bool asked = paper->how == DOCS_HOW_APPROVED || paper->how == DOCS_HOW_PERSON;
    if (asked != (paper->person != 0)) return false;
    if (asked) return paper->author_kind != DOCS_BY_PROGRAM;
    return paper->author_kind == (paper->how == DOCS_HOW_AGENT ? DOCS_BY_AGENT : DOCS_BY_PROGRAM);
}

bool docs_paper_fits(const docs_paper_agreed *paper) {
    bool of_an_item = docs_item_is_there(&paper->item);
    if (!docs_key_is_whole(&paper->item) || of_an_item != (paper->item_number != 0)) return false;
    if (!of_an_item && paper->kind != DOCS_PAPER_DECISION) return false;
    if ((paper->kind == DOCS_PAPER_DECISION) != (paper->ask != 0)) return false;
    if (paper->kind != DOCS_PAPER_PAGES && paper->bytes > DOCS_TEXT_MOST) return false;
    return paper->place <= paper->papers && docs_digest_is_there(paper->digest) && who_agreed_fits(paper);
}

void docs_paper_that_waits(const docs_paper_waits *event, docs_paper_agreed *paper) {
    memset(paper, 0, sizeof *paper);
    memcpy(paper, (const unsigned char *)event + offsetof(docs_paper_waits, item), offsetof(docs_paper_agreed, spare));
}

bool docs_paper_waits_fits(const docs_paper_waits *event) {
    docs_paper_agreed paper;
    if (event->why == DOCS_WAITS_FOR_DESIGN && event->kind != DOCS_PAPER_PAGES) return false;
    docs_paper_that_waits(event, &paper);
    return docs_paper_fits(&paper);
}

static uint32_t target_parts(const docs_linked *event) {
    uint32_t parts = event->target_number != 0 ? HAS_NUMBER : 0;
    if (docs_item_is_there(&event->target_item)) parts |= HAS_KEY;
    if (event->target_project != 0) parts |= HAS_PROJECT;
    if (event->target_bytes != 0) parts |= HAS_TEXT;
    if (docs_digest_is_there(event->target_digest)) parts |= HAS_DIGEST;
    return parts;
}

static bool target_fits(const docs_linked *event) {
    uint32_t parts = target_parts(event);
    switch (event->target_kind) {
    case DOCS_TARGET_DOCUMENT: return parts == HAS_NUMBER;
    case DOCS_TARGET_ITEM: return parts == HAS_NUMBER || parts == HAS_KEY || parts == (HAS_NUMBER | HAS_KEY);
    case DOCS_TARGET_FOLDER: return parts == (HAS_PROJECT | HAS_TEXT) && docs_folder_fits(docs_event_text(&docs_linked_entry, event, DOCS_FIRST_TEXT));
    case DOCS_TARGET_ADDRESS: return parts == HAS_TEXT;
    default: return parts == (HAS_DIGEST | HAS_TEXT);
    }
}

bool docs_linked_fits(const docs_linked *event) {
    if (event->target_version != 0 && event->target_kind != DOCS_TARGET_DOCUMENT) return false;
    if ((event->made_by == DOCS_MADE_BY_TEXT) != (event->version != 0)) return false;
    return docs_key_is_whole(&event->target_item) && target_fits(event);
}

static bool commit_fits(const docs_folders_landed *event) {
    static const uint8_t none[DOCS_DIGEST_BYTES - DOCS_SHORT_ID_BYTES];
    if (!docs_digest_is_there(event->commit)) return false;
    if (event->id_bytes == DOCS_DIGEST_BYTES) return true;
    return event->id_bytes == DOCS_SHORT_ID_BYTES && memcmp(event->commit + DOCS_SHORT_ID_BYTES, none, sizeof none) == 0;
}

bool docs_folders_landed_fits(const docs_folders_landed *event) {
    ev_bytes list = docs_event_text(&docs_folders_landed_entry, event, DOCS_FIRST_TEXT);
    ev_bytes folder;
    uint32_t count = 0;
    while (docs_folder_next(&list, &folder)) {
        if (!docs_folder_fits(folder)) return false;
        count++;
    }
    return list.len == 0 && count == event->folders && docs_key_is_whole(&event->item) && commit_fits(event);
}
