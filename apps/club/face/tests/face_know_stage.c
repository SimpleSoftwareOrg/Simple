#include "apps/club/face/tests/face_know_stage.h"

#include <string.h>

#include "lib/sim/testfit/testfit.h"

static house_roles_book know_roles;
static knowhow_book know_book;
static knowhow_text know_text;
static knowhow_receipts know_receipts;
static invented_knowhow_stores know_stores = {.book = &know_book, .text = &know_text, .receipts = &know_receipts};

static void know_person(uint32_t number, uint8_t active, const char *email) {
    house_roles_person *person = &know_roles.people[number - 1];
    size_t bytes = strlen(email);
    *person = (house_roles_person){.number = number, .active = active, .email_bytes = testfit_u8(bytes),
                                   .held = HOUSE_ROLES_HAS_NAME | HOUSE_ROLES_HAS_EMAIL | HOUSE_ROLES_HAS_ACTIVE};
    memcpy(person->email, email, bytes);
}

static void know_people(void) {
    static const char owner[] = "caller03@example.org";
    memset(&know_roles, 0, sizeof know_roles);
    know_person(KNOW_STAGE_STAFF, 1, "caller01@example.org");
    know_person(KNOW_STAGE_READ, 1, "caller02@example.org");
    know_person(KNOW_STAGE_OWNER, 1, owner);
    know_person(KNOW_STAGE_REMOVED, 0, "caller05@example.org");
    memcpy(know_roles.owners[0], owner, sizeof owner - 1);
    know_roles.owner_bytes[0] = testfit_u8(sizeof owner - 1u);
    know_roles.owner_count = 1;
}

bool face_know_stage_begin(face_day_stage *stage, invented_words words) {
    know_people();
    stage->roles = &know_roles;
    stage->articles = &know_book;
    stage->article_text = &know_text;
    stage->receipts = &know_receipts;
    return invented_knowhow_fill(words, &know_stores);
}

bool face_know_stage_article(uint32_t article, const char *title, const char *body) {
    return invented_knowhow_put_plain(&know_stores, article, title, body);
}

static knowhow_keep_article *know_article_of(uint32_t article) {
    for (uint32_t index = 0; index < know_book.count; index++) {
        if (know_book.articles[index].article == article) return &know_book.articles[index];
    }
    return NULL;
}

static bool know_folded(uint16_t kind, const void *payload, uint32_t bytes) {
    const ev_head head = {.len = bytes, .kind = kind, .seq = 1};
    void *const states[] = {&know_book, &know_text, &know_receipts};
    bool folded = false;
    for (uint16_t place = 0; place < knowhow_keep_module.selector_count; place++) {
        const ev_selector *selector = &knowhow_keep_module.selectors[place];
        for (uint16_t index = 0; index < selector->fold_count; index++) {
            const ev_fold *fold = &selector->folds[index];
            if (fold->kind != kind) continue;
            fold->fold(states[place], &head, payload);
            folded = true;
        }
    }
    return folded;
}

bool face_know_stage_read(uint32_t article, uint32_t person) {
    const knowhow_keep_article *held = know_article_of(article);
    if (held == NULL) return false;
    const knowhow_read done = {.article = article, .version = held->latest, .person = person};
    return know_folded(KNOWHOW_READ, &done, sizeof done);
}

bool face_know_stage_archive(uint32_t article) {
    const knowhow_archived archived = {.article = article, .editor = KNOW_STAGE_OWNER, .archived = 1};
    return know_folded(KNOWHOW_ARCHIVED, &archived, sizeof archived) && know_article_of(article)->marks.archived == 1;
}

void face_know_stage_lose_text(uint32_t article) {
    for (uint32_t index = 0; index < know_text.count; index++) {
        if (know_text.entries[index].article == article) know_text.entries[index].article = UINT32_MAX;
    }
}

bool face_know_stage_require_all(uint32_t article) {
    const knowhow_readers_set required = {.article = article, .editor = KNOW_STAGE_OWNER, .everyone = 1};
    return know_folded(KNOWHOW_READERS_SET, &required, sizeof required) && know_article_of(article)->marks.everyone == 1;
}

bool face_know_stage_set_time(uint32_t article, int64_t changed_us) {
    knowhow_keep_article *held = know_article_of(article);
    if (held == NULL) return false;
    held->changed_us = changed_us;
    return true;
}

bool face_know_stage_only_owners(uint32_t article, uint32_t linked_from) {
    const knowhow_linked link = {.article = linked_from, .target = article, .editor = KNOW_STAGE_OWNER, .linked = 1};
    knowhow_keep_article *held = know_article_of(article);
    uint32_t before = know_book.unapplied;
    if (held == NULL) return false;
    held->access = KNOWHOW_ACCESS_OWNERS;
    return know_folded(KNOWHOW_LINKED, &link, sizeof link) && know_book.unapplied == before;
}

bool face_know_stage_name_reader(uint32_t article, uint32_t person) {
    knowhow_keep_article *held = know_article_of(article);
    if (held == NULL || held->marks.reader_count >= KNOWHOW_READERS_PEOPLE) return false;
    held->marks.readers[held->marks.reader_count] = person;
    held->marks.reader_count++;
    return true;
}

bool face_know_stage_checked(uint32_t article, uint32_t person) {
    const knowhow_checked checked = {.article = article, .version = 1, .checker = person, .day = KNOWHOW_DAY_MAX};
    uint32_t before = know_book.unapplied;
    return know_folded(KNOWHOW_CHECKED, &checked, sizeof checked) && know_book.unapplied == before;
}

bool face_know_stage_set_plain_empty(uint32_t article) {
    static const char title[] = "Empty";
    _Alignas(8) unsigned char payload[sizeof(knowhow_article_set) + sizeof title];
    knowhow_article_set event = {.article = article, .version = 1, .editor = KNOW_STAGE_OWNER,
                                 .category = 1, .access = KNOWHOW_ACCESS_STAFF, .title_bytes = sizeof title - 1u};
    memcpy(payload, &event, sizeof event);
    memcpy(payload + sizeof event, title, sizeof title - 1u);
    uint32_t bytes = testfit_u32(sizeof event + sizeof title - 1u);
    return know_folded(KNOWHOW_ARTICLE_SET, payload, bytes);
}
