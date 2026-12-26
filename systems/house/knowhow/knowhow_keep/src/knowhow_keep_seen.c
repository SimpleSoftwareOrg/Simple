#include <stdbool.h>
#include <stdint.h>

#include "systems/house/knowhow/knowhow_keep/knowhow_keep.h"

uint32_t knowhow_keep_links(const knowhow_keep_article *article) {
    return article->marks.link_count < KNOWHOW_KEEP_LINKS ? article->marks.link_count : KNOWHOW_KEEP_LINKS;
}

bool knowhow_keep_linked(const knowhow_keep_article *article, uint32_t target) {
    uint32_t count = knowhow_keep_links(article);
    for (uint32_t place = 0; place < count; place++) {
        if (article->marks.links[place] == target) return true;
    }
    return false;
}

bool knowhow_keep_required(const knowhow_keep_article *article) {
    const knowhow_keep_marks *marks = &article->marks;
    return marks->roles != 0u || marks->positions != 0u || marks->everyone != 0u || marks->reader_count != 0u;
}

bool knowhow_keep_asked_of(const knowhow_keep_article *article, uint32_t person) {
    const knowhow_keep_marks *marks = &article->marks;
    return marks->everyone != 0u || marks->roles != 0u || marks->positions != 0u || knowhow_keep_named(article, person);
}

bool knowhow_keep_named(const knowhow_keep_article *article, uint32_t person) {
    uint32_t count = article->marks.reader_count < KNOWHOW_READERS_PEOPLE ? article->marks.reader_count : KNOWHOW_READERS_PEOPLE;
    if (person == 0u) return false;
    for (uint32_t place = 0; place < count; place++) {
        if (article->marks.readers[place] == person) return true;
    }
    return false;
}

const knowhow_receipt *knowhow_keep_receipt(const knowhow_receipts *receipts, uint32_t article) {
    uint32_t count = 0;
    if (receipts == NULL || article == 0u) return NULL;
    count = receipts->count < KNOWHOW_KEEP_ARTICLES ? receipts->count : KNOWHOW_KEEP_ARTICLES;
    for (uint32_t index = 0; index < count; index++) {
        if (receipts->receipts[index].article == article) return &receipts->receipts[index];
    }
    return NULL;
}

uint32_t knowhow_keep_reader(const knowhow_receipts *receipts, uint32_t person) {
    uint32_t count = receipts->reader_count < KNOWHOW_KEEP_READERS ? receipts->reader_count : KNOWHOW_KEEP_READERS;
    if (person == 0u) return KNOWHOW_KEEP_READERS;
    for (uint32_t place = 0; place < count; place++) {
        if (receipts->readers[place] == person) return place;
    }
    return KNOWHOW_KEEP_READERS;
}

bool knowhow_keep_has_read(const knowhow_receipts *receipts, uint32_t article, uint32_t version, uint32_t person) {
    const knowhow_receipt *receipt = knowhow_keep_receipt(receipts, article);
    uint32_t place = 0;
    if (receipt == NULL || receipt->version != version) return false;
    place = knowhow_keep_reader(receipts, person);
    return place < KNOWHOW_KEEP_READERS && (receipt->readers & ((uint64_t)1u << place)) != 0u;
}

bool knowhow_keep_reader_room(const knowhow_receipts *receipts, uint32_t person) {
    if (knowhow_keep_reader(receipts, person) < KNOWHOW_KEEP_READERS) return true;
    return receipts->reader_count < KNOWHOW_KEEP_READERS;
}
