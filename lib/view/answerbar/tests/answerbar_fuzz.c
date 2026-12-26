#include <stdlib.h>
#include <string.h>

#include "lib/view/answerbar/tests/answerbar_page_kit.h"

enum { FUZZ_STEP = 3, FUZZ_STEPS = 120, FUZZ_KINDS = 8, FUZZ_TICK_MS = 100, FUZZ_WAIT_MS = 2000 };

typedef struct fuzz_facts {
    uint64_t now;
    uint64_t shown_at;
    uint64_t pressed_at;
    uint32_t chosen;
    uint32_t version;
    uint32_t shown;
    bool done;
} fuzz_facts;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static answerbar_kit fuzz_kit;
static answerbar_page fuzz_first;
static answerbar_page fuzz_page;
static fuzz_facts fuzz_now;

static void fuzz_require(bool holds) {
    if (!holds) abort();
}

static void fuzz_show(void) {
    uint8_t before[SCREENASKS_HASH_BYTES];
    bool stale = fuzz_kit.bar.phase == ANSWERBAR_STALE;
    memcpy(before, fuzz_kit.bar.offer, sizeof before);
    fuzz_require(answerbar_kit_show(&fuzz_kit, fuzz_now.now));
    if (!stale && memcmp(before, fuzz_kit.bar.offer, sizeof before) == 0) return;
    fuzz_now.shown_at = fuzz_now.now;
    fuzz_now.chosen = 0;
    fuzz_now.shown = fuzz_now.version;
    fuzz_now.done = false;
}

static void fuzz_decide(uint32_t pick) {
    fuzz_kit.decision = answerbar_kit_decision(ANSWERBAR_KIT_REVIEW);
    if (pick % 4u == 1) fuzz_kit.decision = answerbar_kit_decision(ANSWERBAR_KIT_RELEASE);
    if (pick % 4u == 2) fuzz_kit.decision = answerbar_kit_decision(ANSWERBAR_KIT_DRAWINGS);
    fuzz_kit.decision.remarks = pick / 4u % 3u;
    memcpy(fuzz_kit.decision.shown, fuzz_kit.newest, sizeof fuzz_kit.newest);
    fuzz_show();
}

static uint32_t fuzz_wanted(void) {
    if (fuzz_kit.decision.remarks == 0) return fuzz_now.chosen;
    uint32_t wanted = 0;
    for (uint32_t slot = 1; slot <= fuzz_kit.decision.count; slot++) {
        if (fuzz_kit.decision.answers[slot - 1].kind == ANSWERBAR_BACK) wanted = slot;
    }
    return wanted;
}

static void fuzz_answered(uint32_t slot) {
    const answerbar_given *given = &fuzz_kit.given;
    fuzz_require(fuzz_now.shown == fuzz_now.version && memcmp(given->shown, fuzz_kit.newest, sizeof given->shown) == 0);
    fuzz_require(slot != 0 && slot == fuzz_wanted() && given->slot == slot && given->work == fuzz_kit.decision.work);
    fuzz_require(fuzz_now.now - fuzz_now.shown_at >= SCREENASKS_WAIT_MS && given->person == ANSWERBAR_KIT_ASH);
    fuzz_require(given->remarks == fuzz_kit.decision.remarks);
}

static void fuzz_choose(uint32_t slot) {
    answerbar_told told = answerbar_kit_choose(&fuzz_kit, slot, fuzz_now.now);
    fuzz_require(told <= ANSWERBAR_CHOSEN && told != ANSWERBAR_AGAIN && answerbar_kit_nothing_given(&fuzz_kit));
    if (told != ANSWERBAR_CHOSEN) return;
    fuzz_require(slot >= 1 && slot <= fuzz_kit.decision.count && fuzz_now.now - fuzz_now.shown_at >= ANSWERBAR_REST_MS);
    fuzz_now.chosen = slot;
}

static void fuzz_give(uint32_t slot) {
    answerbar_told told = answerbar_kit_give(&fuzz_kit, slot, fuzz_now.now);
    bool touch = slot >= 1 && slot <= fuzz_kit.decision.count && fuzz_kit.decision.answers[slot - 1].touch;
    fuzz_require((told == ANSWERBAR_GIVEN) != answerbar_kit_nothing_given(&fuzz_kit));
    if (told == ANSWERBAR_GIVEN) fuzz_answered(slot);
    if (told == ANSWERBAR_GIVEN) fuzz_require(!touch);
    if (told == ANSWERBAR_TOUCH) fuzz_require(touch && slot == fuzz_wanted());
    if (told == ANSWERBAR_TOUCH) fuzz_now.pressed_at = fuzz_now.now;
    if (told == ANSWERBAR_CHANGED) fuzz_require(fuzz_now.shown != fuzz_now.version);
}

static void fuzz_touch(uint32_t back) {
    uint64_t touched = fuzz_now.now - back * (uint64_t)FUZZ_TICK_MS;
    answerbar_told told = answerbar_kit_touch(&fuzz_kit, touched, fuzz_now.now);
    fuzz_require((told == ANSWERBAR_GIVEN) != answerbar_kit_nothing_given(&fuzz_kit));
    if (told != ANSWERBAR_GIVEN) return;
    fuzz_answered(fuzz_kit.given.slot);
    fuzz_require(touched >= fuzz_now.pressed_at && fuzz_now.now - fuzz_now.pressed_at <= ANSWERBAR_TOUCH_MS);
}

static void fuzz_store(bool good) {
    answerbar_told told = answerbar_kit_stored(&fuzz_kit, good, fuzz_now.now);
    if (told == ANSWERBAR_GIVEN) fuzz_require(good);
    if (told == ANSWERBAR_GIVEN) fuzz_now.done = true;
}

static void fuzz_step(const uint8_t *bytes) {
    uint32_t pick = bytes[1];
    fuzz_now.now += bytes[2] * (uint64_t)(bytes[2] >= 250u ? FUZZ_TICK_MS * 100 : FUZZ_TICK_MS / 10);
    switch (bytes[0] % FUZZ_KINDS) {
        case 0: fuzz_decide(pick); break;
        case 1:
            fuzz_now.version = pick % 3u + 1;
            answerbar_kit_version(&fuzz_kit, fuzz_now.version);
            break;
        case 2: fuzz_touch(pick % 32u); break;
        case 3: fuzz_store(pick % 2u == 0); break;
        case 4:
        case 5: fuzz_choose(pick % 7u); break;
        default: fuzz_give(pick % 7u); break;
    }
}

static void fuzz_look(void) {
    fuzz_require(answerbar_page_kit(&fuzz_page, &fuzz_kit));
    fuzz_require(answerbar_page_says(&fuzz_page, "/answerbar/main", "Done: ") == fuzz_now.done);
    fuzz_require(fuzz_page.surface.comp_count == fuzz_first.surface.comp_count);
    bool ready = answerbar_page_says(&fuzz_page, "/answerbar/main", "\"ready\":true");
    fuzz_require(ready == (fuzz_kit.bar.phase == ANSWERBAR_ASKING && fuzz_wanted() != 0));
}

static void fuzz_finish(void) {
    fuzz_decide(0);
    fuzz_kit.decision.work++;
    fuzz_show();
    fuzz_now.now += FUZZ_WAIT_MS;
    fuzz_choose(1);
    fuzz_give(1);
    fuzz_require(fuzz_kit.given.slot == 1);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    fuzz_now = (fuzz_facts){0};
    fuzz_require(answerbar_kit_start(&fuzz_kit, ANSWERBAR_KIT_REVIEW));
    answerbar_kit_version(&fuzz_kit, 1);
    fuzz_now.version = 1;
    fuzz_decide(0);
    fuzz_require(answerbar_page_kit(&fuzz_first, &fuzz_kit));
    for (size_t place = 0; place + FUZZ_STEP <= size && place < (size_t)FUZZ_STEPS * FUZZ_STEP; place += FUZZ_STEP) {
        fuzz_step(data + place);
        fuzz_look();
    }
    fuzz_finish();
    return 0;
}
