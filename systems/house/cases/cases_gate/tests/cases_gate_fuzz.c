#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/house/cases/cases_gate/tests/cases_gate_bench.h"
#include "systems/house/foreign/house_foreign.h"
#include "systems/house/shared/house_access/house_access.h"

static const int64_t permit_us = (int64_t)CASES_MEDIA_PERMIT_MS * 1000;
static const int64_t hour_us = (int64_t)CASES_MEDIA_UPLOAD_MS * 1000;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { STEP_BYTES = 6, STEPS_MAX = 16, CASES = 2, ARTICLE = 2, PEOPLE = 5, ITEMS = 64, ACTS = 13, NOT_FOUND = 404, LATER = 503 };

typedef struct gate_model {
    uint32_t media[ITEMS];
    uint32_t place[ITEMS];
    bool removed[ITEMS];
    uint32_t count;
    uint32_t last;
    uint32_t last_place;
    int64_t now_us;
    int64_t opened_us;
    bool erased[CASES];
    bool active[PEOPLE];
    bool owner;
    uint8_t access;
    bool narrowed;
    uint8_t level[CASES][PEOPLE];
} gate_model;

static gate_model model;

static void require(bool holds) {
    if (!holds) abort();
}

static bool may_article(uint32_t person, bool adds) {
    if (person == 0u || person >= PEOPLE || !model.active[person] || model.access == 0u) return false;
    if (person == GATE_OWNER && model.owner) return true;
    return !adds && model.access == HOUSE_ARTICLE_STAFF;
}

static bool may(uint32_t place, uint32_t person) {
    if (place == ARTICLE) return may_article(person, false);
    if (place >= CASES || person == 0u || person >= PEOPLE || model.erased[place] || !model.active[person]) return false;
    if (person == GATE_OWNER && model.owner) return true;
    return model.level[place][person] != CASES_LEVEL_REVOKED;
}

static bool may_get(uint8_t route, uint32_t media, uint32_t person) {
    if (route == UPLOAD_ASK_ORIGINAL && (person != GATE_OWNER || !model.owner)) return false;
    for (uint32_t index = 0; index < model.count; index++) {
        if (model.media[index] != media) continue;
        if (model.removed[index] || (route == UPLOAD_ASK_ORIGINAL && model.place[index] == ARTICLE)) return false;
        return may(model.place[index], person);
    }
    return false;
}

static bool held(uint8_t route, uint32_t media, uint32_t person) {
    if (may_get(route, media, person)) return true;
    for (uint32_t index = 0; index < model.count; index++) {
        if (model.media[index] != media || model.place[index] != ARTICLE || model.removed[index]) continue;
        return model.narrowed && route == UPLOAD_ASK_GET && model.active[person];
    }
    return false;
}

static void permits_hold(void) {
    const cases_media_desk *desk = gate_desk();
    require(desk != NULL && desk->dropped == 0u);
    for (uint32_t index = 0; index < CASES_MEDIA_PERMITS; index++) {
        const cases_media_permit *permit = &desk->permits[index];
        uint8_t route = permit->act == CASES_MEDIA_ORIGINAL ? UPLOAD_ASK_ORIGINAL : UPLOAD_ASK_GET;
        if (permit->person != 0u && permit->cut == 0u) require(held(route, permit->media, permit->person));
    }
}

static void get(const uint8_t *bytes) {
    uint32_t person = bytes[1] % PEOPLE;
    uint32_t media = model.count == 0u ? bytes[2] : model.media[bytes[2] % model.count];
    uint8_t route = bytes[5] % 2u == 0u ? UPLOAD_ASK_GET : UPLOAD_ASK_ORIGINAL;
    upload_answer answer = {0};
    if (bytes[3] % 8u == 0u) media ^= bytes[4];
    gate_ask(route, media, gate_emails[person]);
    require(gate_count(CASES_UPLOAD_ANSWER) + gate_count(CASES_UPLOAD_SERVE) == 1u && gate_count(CASES_MEDIA_SEEN) == 1u);
    if (gate_count(CASES_UPLOAD_SERVE) == 1u) {
        require(may_get(route, media, person));
        return;
    }
    require(gate_output(CASES_UPLOAD_ANSWER, &answer, sizeof answer));
    require(answer.status == (may_get(route, media, person) ? LATER : NOT_FOUND));
    require(answer.upload == 0u && answer.media == 0u && answer.bytes == 0u && answer.parts == 0u);
}

static void open_upload(const uint8_t *bytes) {
    uint32_t place = bytes[2] % CASES;
    cases_upload_opened opened = {0};
    gate_open(GATE_CASE + place, 5, UPLOAD_KIND_IMAGE, gate_emails[bytes[1] % PEOPLE]);
    require(gate_count(CASES_UPLOAD_ANSWER) == 1u);
    if (!gate_output(CASES_UPLOAD_OPENED, &opened, sizeof opened)) return;
    require(may(place, bytes[1] % PEOPLE) && opened.upload != 0u);
    model.last = opened.upload;
    model.last_place = place;
    model.opened_us = model.now_us;
}

static void open_article(const uint8_t *bytes) {
    uint32_t person = bytes[1] % PEOPLE;
    cases_article_upload opened = {0};
    gate_open_article(GATE_ARTICLE, 5, UPLOAD_KIND_IMAGE, gate_emails[person]);
    require(gate_count(CASES_UPLOAD_ANSWER) == 1u && gate_count(CASES_UPLOAD_OPENED) == 0u);
    if (!gate_output(CASES_ARTICLE_UPLOAD, &opened, sizeof opened)) return;
    require(may_article(person, true) && opened.upload != 0u && opened.article == GATE_ARTICLE);
    model.last = opened.upload;
    model.last_place = ARTICLE;
    model.opened_us = model.now_us;
}

static void change_article(const uint8_t *bytes) {
    model.access = bytes[1] % 2u == 0u ? HOUSE_ARTICLE_STAFF : HOUSE_ARTICLE_OWNERS;
    if (model.access == HOUSE_ARTICLE_OWNERS) model.narrowed = true;
    gate_article(GATE_ARTICLE, model.access);
}

static void remove_file(const uint8_t *bytes) {
    uint32_t index = model.count == 0u ? 0u : bytes[1] % model.count;
    uint32_t article = bytes[2] % 4u == 0u ? GATE_ARTICLE + 1u : GATE_ARTICLE;
    bool takes = model.count != 0u && model.place[index] == ARTICLE && article == GATE_ARTICLE;
    if (model.count == 0u) return;
    gate_remove(model.media[index], article);
    require(gate_count(CASES_UPLOAD_SWEEP) == (takes ? 1u : 0u));
    if (takes) model.removed[index] = true;
}

static void store(const uint8_t *bytes) {
    cases_media_set item = {0};
    gate_store(model.last, 5, UPLOAD_TYPE_JPEG, bytes[3] % 4u == 0u ? bytes[4] : UPLOAD_PUT_OK);
    require(gate_count(CASES_UPLOAD_ANSWER) == 1u);
    if (!gate_output(CASES_MEDIA_SET, &item, sizeof item)) return;
    require(model.now_us - model.opened_us < hour_us);
    require(item.owner_kind == (model.last_place == ARTICLE ? CASES_OWNER_ARTICLE : CASES_OWNER_CASE));
    require(model.count < ITEMS && item.owner == GATE_CASE + model.last_place % ARTICLE);
    require(model.last_place == ARTICLE ? may_article(item.editor, true) : may(model.last_place, item.editor));
    model.media[model.count] = item.media;
    model.place[model.count] = model.last_place;
    model.count++;
}

static void change_people(const uint8_t *bytes) {
    people_removed removed = {.person = 1u + bytes[1] % (PEOPLE - 1u)};
    people_owners_seeded nobody = {0};
    if (bytes[2] % 4u == 0u) {
        model.owner = false;
        gate_deliver(HOUSE_FOREIGN_PEOPLE_OWNERS_SEEDED, &nobody, sizeof nobody);
        return;
    }
    model.active[removed.person] = false;
    gate_deliver(HOUSE_FOREIGN_PEOPLE_REMOVED, &removed, sizeof removed);
}

static void change_access(const uint8_t *bytes) {
    uint32_t place = bytes[2] % CASES;
    uint32_t person = 1u + bytes[1] % (PEOPLE - 1u);
    uint8_t level = bytes[3] % (CASES_LEVEL_CONTRIBUTE + 1u);
    model.level[place][person] = level;
    gate_grant(GATE_CASE + place, person, level, 0);
}

static void ask_anything(const uint8_t *bytes) {
    upload_asked asked = {.starts = bytes[5] % 2u == 0u ? GATE_STARTS : bytes[5], .bytes = (uint64_t)bytes[1] << (bytes[2] % 40u),
                          .number = bytes[3] % 2u == 0u ? model.last : bytes[3], .case_id = GATE_CASE + bytes[4] % 4u,
                          .route = 1u + bytes[1] % 6u, .kind = 1u + bytes[3] % 2u, .scope = 1u + bytes[4] % 3u};
    gate_send(&asked, gate_emails[bytes[5] % PEOPLE]);
    require(gate_count(CASES_UPLOAD_ANSWER) + gate_count(CASES_UPLOAD_SERVE) <= 1u);
}

static void erase(const uint8_t *bytes) {
    if (bytes[3] % 4u != 0u) return;
    model.erased[bytes[2] % CASES] = true;
    gate_erase(GATE_CASE + bytes[2] % CASES);
}

static void wait(const uint8_t *bytes) {
    model.now_us += (int64_t)bytes[1] * (permit_us / 64);
    gate_at(model.now_us);
}

static bool article_step(uint8_t act, const uint8_t *bytes) {
    switch (act) {
    case 7: open_article(bytes); return true;
    case 8: change_article(bytes); return true;
    case 9: remove_file(bytes); return true;
    case 10: store(bytes); return true;
    default: return false;
    }
}

static void step(const uint8_t *bytes) {
    uint8_t act = bytes[0] % ACTS;
    if (article_step(act, bytes)) {
        permits_hold();
        return;
    }
    switch (act) {
    case 0: open_upload(bytes); break;
    case 1: store(bytes); break;
    case 2: change_access(bytes); break;
    case 3: change_people(bytes); break;
    case 4: erase(bytes); break;
    case 5: ask_anything(bytes); break;
    case 6: wait(bytes); break;
    default: get(bytes); break;
    }
    permits_hold();
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    require(gate_reset());
    memset(&model, 0, sizeof model);
    model.owner = true;
    model.now_us = gate_time_us;
    model.active[GATE_OWNER] = model.active[GATE_STAFF] = model.active[GATE_VIEWER] = true;
    model.level[0][GATE_STAFF] = CASES_LEVEL_CONTRIBUTE;
    model.level[0][GATE_VIEWER] = CASES_LEVEL_VIEW;
    for (size_t place = 0; place + STEP_BYTES <= size && place < (size_t)STEPS_MAX * STEP_BYTES; place += STEP_BYTES) {
        step(data + place);
    }
    return 0;
}
