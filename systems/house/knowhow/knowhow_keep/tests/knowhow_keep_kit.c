#include "systems/house/knowhow/knowhow_keep/src/knowhow_keep_glue.h"
#include "systems/house/knowhow/knowhow_keep/tests/knowhow_keep_kit.h"

#include <string.h>

#include "lib/sim/testfit/testfit.h"

static _Alignas(8) unsigned char kit_payload[KIT_PAYLOAD_BYTES];
const int64_t knowhow_kit_time_us = 1797000000000000;
static uint64_t kit_seq = 1;
static int64_t kit_time = 1797000000000000;

static uint32_t length_of(const char *text) {
    return text == NULL ? 0u : testfit_u32(strlen(text));
}

uint32_t knowhow_kit_payload(const knowhow_kit_article *spec, unsigned char *payload, uint32_t cap) {
    knowhow_article_set event = {.article = spec->article, .version = spec->version, .editor = spec->editor,
                                 .category = spec->category, .access = spec->access, .flags = spec->flags,
                                 .title_bytes = testfit_u16(length_of(spec->texts[0])), .body_bytes = testfit_u16(length_of(spec->texts[1])),
                                 .steps_bytes = testfit_u16(length_of(spec->texts[2])), .tags_bytes = testfit_u16(length_of(spec->texts[3]))};
    uint32_t used = sizeof event;
    for (uint32_t part = 0; part < KNOWHOW_KEEP_PARTS; part++) {
        uint32_t length = length_of(spec->texts[part]);
        if (used + length > cap) return 0;
        if (length > 0u) memcpy(payload + used, spec->texts[part], length);
        used += length;
    }
    memcpy(payload, &event, sizeof event);
    return used;
}

void knowhow_kit_at(int64_t time_us) {
    kit_time = time_us;
}

static void knowhow_kit_fold_book_more(knowhow_book *state, const ev_head *head, const unsigned char *payload) {
    if (head->kind == KNOWHOW_CHECKED) {
        knowhow_checked event;
        memcpy(&event, payload, sizeof event);
        knowhow_keep_book_on_checked(state, head, &event);
    } else if (head->kind == KNOWHOW_ARCHIVED) {
        knowhow_archived event;
        memcpy(&event, payload, sizeof event);
        knowhow_keep_book_on_archived(state, head, &event);
    } else if (head->kind == KNOWHOW_REQUIRED_SET) {
        knowhow_required_set event;
        memcpy(&event, payload, sizeof event);
        knowhow_keep_book_on_required_set(state, head, &event);
    } else if (head->kind == KNOWHOW_READERS_SET) {
        knowhow_readers_set event;
        memcpy(&event, payload, sizeof event);
        knowhow_keep_book_on_readers_set(state, head, &event);
    }
}

static void knowhow_kit_fold_book_core(knowhow_book *state, const ev_head *head, const unsigned char *payload) {
    if (head->kind == KNOWHOW_BODY_STORED) {
        knowhow_body_stored event;
        memcpy(&event, payload, sizeof event);
        knowhow_keep_book_on_body_stored(state, head, &event);
    } else if (head->kind == EV_KIND_STARTED) {
        ev_started event;
        memcpy(&event, payload, sizeof event);
        knowhow_keep_book_on_started(state, head, &event);
    } else if (head->kind == KNOWHOW_LINKED) {
        knowhow_linked event;
        memcpy(&event, payload, sizeof event);
        knowhow_keep_book_on_linked(state, head, &event);
    } else {
        knowhow_kit_fold_book_more(state, head, payload);
    }
}

static void knowhow_kit_fold_book(knowhow_book *state, const ev_head *head, const unsigned char *payload) {
    if (head->kind == KNOWHOW_ARTICLE_SET) {
        knowhow_article_set event;
        uint32_t fixed = sizeof event;
        ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
        memcpy(&event, payload, sizeof event);
        knowhow_keep_book_on_article_set(state, head, &event, tail);
    } else {
        knowhow_kit_fold_book_core(state, head, payload);
    }
}

void knowhow_kit_fold(knowhow_keep_state *state, uint16_t kind, const void *payload, uint32_t bytes) {
    ev_head head = {.len = bytes, .kind = kind, .seq = kit_seq, .time_us = kit_time};
    kit_seq++;
    knowhow_kit_fold_book(&state->book, &head, payload);
    if (kind == KNOWHOW_ARTICLE_SET) {
        knowhow_article_set event;
        uint32_t fixed = sizeof event;
        ev_bytes tail = {.bytes = (const unsigned char *)payload + fixed, .len = bytes - fixed};
        memcpy(&event, payload, sizeof event);
        knowhow_keep_text_on_article_set(&state->text, &head, &event, tail);
    } else if (kind == KNOWHOW_READ) {
        knowhow_read event;
        memcpy(&event, payload, sizeof event);
        knowhow_keep_receipts_on_read(&state->receipts, &head, &event);
    }
}

void knowhow_kit_set(knowhow_keep_state *state, const knowhow_kit_article *spec) {
    uint32_t bytes = knowhow_kit_payload(spec, kit_payload, sizeof kit_payload);
    knowhow_kit_fold(state, KNOWHOW_ARTICLE_SET, kit_payload, bytes);
}

void knowhow_kit_hash(uint32_t article, uint32_t version, uint8_t *hash) {
    for (uint32_t index = 0; index < KNOWHOW_HASH_BYTES; index++) hash[index] = testfit_low_u8((int64_t)(article + version * 7u + index));
}

void knowhow_kit_stored(knowhow_keep_state *state, uint32_t article, uint32_t version, uint32_t bytes) {
    knowhow_body_stored event = {.article = article, .version = version, .bytes = bytes};
    knowhow_kit_hash(article, version, event.hash);
    knowhow_kit_fold(state, KNOWHOW_BODY_STORED, &event, sizeof event);
}

void knowhow_kit_started(knowhow_keep_state *state, uint64_t starts) {
    ev_started event = {.starts = starts};
    knowhow_kit_fold(state, EV_KIND_STARTED, &event, sizeof event);
}

static bool entries_sound(const knowhow_text *text) {
    uint64_t total = 0;
    if (text->count > KNOWHOW_KEEP_ARTICLES || text->used > KNOWHOW_KEEP_POOL_BYTES) return false;
    for (uint32_t index = 0; index < text->count; index++) {
        const knowhow_text_entry *entry = &text->entries[index];
        if (entry->article == 0u) return false;
        if (entry->bytes == 0u) continue;
        if ((uint64_t)entry->start + entry->bytes > text->used) return false;
        if (entry->bytes != knowhow_keep_total(entry->sizes) + KNOWHOW_KEEP_GAPS) return false;
        total += entry->bytes;
    }
    return total == text->used;
}

static bool fields_sound(const knowhow_keep_article *article) {
    const knowhow_keep_marks *marks = &article->marks;
    if (marks->link_count > KNOWHOW_KEEP_LINKS || marks->archived > 1u || marks->roles > KNOWHOW_ROLES_ALL) return false;
    if (marks->checked_day == 0) return marks->checked_version == 0u && marks->checker == 0u;
    if (marks->checked_day < KNOWHOW_DAY_MIN || marks->checked_day > KNOWHOW_DAY_MAX) return false;
    return marks->checked_version >= 1u && marks->checked_version <= article->latest && marks->checker != 0u;
}

static bool named_sound(const knowhow_keep_marks *marks) {
    if (marks->everyone > 1u || marks->reader_count > KNOWHOW_READERS_PEOPLE) return false;
    for (uint32_t place = 0; place < KNOWHOW_READERS_PEOPLE; place++) {
        bool listed = place < marks->reader_count;
        if (listed != (marks->readers[place] != 0u)) return false;
        for (uint32_t other = 0; listed && other < place; other++) {
            if (marks->readers[other] == marks->readers[place]) return false;
        }
    }
    return true;
}

static bool link_sound(const knowhow_book *book, const knowhow_keep_article *article, uint32_t place) {
    uint32_t target = article->marks.links[place];
    if (place >= article->marks.link_count) return target == 0u;
    if (target == article->article || knowhow_keep_find(book, target) == NULL) return false;
    for (uint32_t other = 0; other < place; other++) {
        if (article->marks.links[other] == target) return false;
    }
    return true;
}

static bool marks_sound(const knowhow_book *book, const knowhow_keep_article *article) {
    if (!fields_sound(article) || !named_sound(&article->marks)) return false;
    for (uint32_t place = 0; place < KNOWHOW_KEEP_LINKS; place++) {
        if (!link_sound(book, article, place)) return false;
    }
    return true;
}

static bool book_sound(const knowhow_book *book) {
    if (book->count > KNOWHOW_KEEP_ARTICLES) return false;
    for (uint32_t index = 0; index < book->count; index++) {
        const knowhow_keep_article *article = &book->articles[index];
        if (article->article == 0u || article->kept == 0u || article->kept > KNOWHOW_KEEP_VERSIONS) return false;
        if (article->versions[article->kept - 1u].number != article->latest) return false;
        if (!marks_sound(book, article)) return false;
    }
    return true;
}

static bool readers_sound(const knowhow_receipts *receipts) {
    if (receipts->reader_count > KNOWHOW_KEEP_READERS) return false;
    for (uint32_t place = 0; place < receipts->reader_count; place++) {
        if (receipts->readers[place] == 0u) return false;
        for (uint32_t other = 0; other < place; other++) {
            if (receipts->readers[other] == receipts->readers[place]) return false;
        }
    }
    return true;
}

static bool receipts_sound(const knowhow_receipts *receipts) {
    uint64_t known = 0;
    if (receipts->count > KNOWHOW_KEEP_ARTICLES || !readers_sound(receipts)) return false;
    known = receipts->reader_count == KNOWHOW_KEEP_READERS ? UINT64_MAX : (((uint64_t)1u << receipts->reader_count) - 1u);
    for (uint32_t index = 0; index < receipts->count; index++) {
        const knowhow_receipt *receipt = &receipts->receipts[index];
        if (receipt->article == 0u || receipt->version == 0u || receipt->readers == 0u) return false;
        if ((receipt->readers & ~known) != 0u) return false;
    }
    return true;
}

bool knowhow_kit_sound(const knowhow_keep_state *state) {
    if (!receipts_sound(&state->receipts)) return false;
    return book_sound(&state->book) && entries_sound(&state->text) && state->book.count == state->text.count;
}

void knowhow_kit_link(knowhow_keep_state *state, uint32_t article, uint32_t target, uint8_t linked) {
    knowhow_linked event = {.article = article, .target = target, .editor = KIT_EDITOR, .linked = linked};
    knowhow_kit_fold(state, KNOWHOW_LINKED, &event, sizeof event);
}

void knowhow_kit_checked(knowhow_keep_state *state, uint32_t article, uint32_t version, int32_t day) {
    knowhow_checked event = {.article = article, .version = version, .checker = KIT_EDITOR, .day = day};
    knowhow_kit_fold(state, KNOWHOW_CHECKED, &event, sizeof event);
}

void knowhow_kit_archived(knowhow_keep_state *state, uint32_t article, uint8_t archived) {
    knowhow_archived event = {.article = article, .editor = KIT_EDITOR, .archived = archived};
    knowhow_kit_fold(state, KNOWHOW_ARCHIVED, &event, sizeof event);
}

void knowhow_kit_required(knowhow_keep_state *state, uint32_t article, uint32_t positions, uint8_t roles) {
    knowhow_required_set event = {.article = article, .editor = KIT_EDITOR, .positions = positions, .roles = roles};
    knowhow_kit_fold(state, KNOWHOW_REQUIRED_SET, &event, sizeof event);
}

void knowhow_kit_readers(knowhow_keep_state *state, const knowhow_readers_set *event) {
    knowhow_kit_fold(state, KNOWHOW_READERS_SET, event, sizeof *event);
}

void knowhow_kit_read(knowhow_keep_state *state, uint32_t article, uint32_t version, uint32_t person) {
    knowhow_read event = {.article = article, .version = version, .person = person};
    knowhow_kit_fold(state, KNOWHOW_READ, &event, sizeof event);
}
