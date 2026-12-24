#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "lib/mod/advicebook/tests/advicebook_bench.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { SUBJECTS = 700, OP_BYTES = 4, OPS_MOST = 40, GUARD = 0xA5, OPS = 8, CROWD = 70, ALMOST = 90, TIME_LOST = 255, STATES = 5, ELEMENTS = 350, FEW = 0 };

typedef struct model {
    uint64_t number;
    int64_t answered_us;
    uint8_t state;
} model;

typedef struct guarded {
    unsigned char before[8];
    advicebook_book book;
    unsigned char after[8];
} guarded;

static const uint64_t rest_us = UINT64_C(7776000000000);
static model models[SUBJECTS];
static uint32_t counts[STATES];
static guarded box;
static uint32_t dropped;
static uint32_t refused;

static void require(bool holds) {
    if (!holds) abort();
}

static void change(uint32_t index, const model *next) {
    counts[models[index].state]--;
    counts[next->state]++;
    models[index] = *next;
}

static bool is_over(const model *entry, int64_t now_us) {
    if (entry->state != ADVICEBOOK_NOT_NOW || now_us < entry->answered_us) return false;
    return (uint64_t)now_us - (uint64_t)entry->answered_us >= rest_us;
}

static int64_t oldest_over(int64_t now_us) {
    int64_t oldest_us = INT64_MAX;
    for (uint32_t index = 0; index < SUBJECTS; index++) {
        if (is_over(&models[index], now_us) && models[index].answered_us < oldest_us) oldest_us = models[index].answered_us;
    }
    return oldest_us;
}

static bool is_full(int64_t now_us) {
    return SUBJECTS - counts[ADVICEBOOK_FREE] == ADVICEBOOK_KNOWN_MOST && oldest_over(now_us) == INT64_MAX;
}

static advicebook_asking expected(const model *entry, int64_t now_us) {
    static const advicebook_asking asked[] = {[ADVICEBOOK_MAKE_A_REQUEST] = ADVICEBOOK_IS_REQUESTED,
                                              [ADVICEBOOK_RARE_BUT_NEEDED] = ADVICEBOOK_IS_NEEDED,
                                              [ADVICEBOOK_NOT_NOW] = ADVICEBOOK_IS_RESTING, [ADVICEBOOK_OPEN] = ADVICEBOOK_IS_OPEN};
    if (entry->state != ADVICEBOOK_FREE && !is_over(entry, now_us)) return asked[entry->state];
    if (counts[ADVICEBOOK_OPEN] == ADVICEBOOK_OPEN_MOST) return ADVICEBOOK_TOO_MANY_OPEN;
    return entry->state == ADVICEBOOK_FREE && is_full(now_us) ? ADVICEBOOK_BOOK_FULL : ADVICEBOOK_IS_NEW;
}

static void forget_the_oldest(int64_t now_us) {
    int64_t oldest_us = oldest_over(now_us);
    uint32_t gone = 0;
    for (uint32_t index = 0; index < SUBJECTS; index++) {
        if (!is_over(&models[index], now_us) || models[index].answered_us != oldest_us) continue;
        if (advicebook_find(&box.book, models[index].number) != NULL) continue;
        change(index, &(model){0});
        gone++;
    }
    require(gone == 1);
}

static uint32_t put_words(uint32_t index, advicebook_found *event, char *text) {
    int length = snprintf(text, ADVICEBOOK_TEXT_MOST, "orders%03uWords.", (unsigned)(index % ELEMENTS));
    *event = (advicebook_found){.figures = advicebook_bench_usual("", "").figures};
    event->figures.project = 1u + index / ELEMENTS;
    event->figures.screen_bytes = 6;
    event->figures.element_bytes = 3;
    event->figures.sentence_bytes = 6;
    return (uint32_t)length;
}

static advicebook_asking refused_for(const advicebook_figures *figures) {
    uint32_t people = figures->most_people_on_one_day;
    bool counted = figures->people_known == ADVICEBOOK_PEOPLE_COUNTED;
    if (people > 0 && people < 5) return ADVICEBOOK_PEOPLE_TOO_FEW;
    if (figures->people_known == 0 || counted == (people == 0) || figures->cases > figures->cases_of) return ADVICEBOOK_BAD_FIGURES;
    return ADVICEBOOK_IS_NEW;
}

static void find(uint32_t index, const ev_head *head, uint8_t code) {
    static char text[ADVICEBOOK_TEXT_MOST];
    advicebook_found event;
    ev_bytes tail = {.bytes = (const unsigned char *)text};
    advicebook_asking wanted = expected(&models[index], head->time_us);
    bool replaces = models[index].state == ADVICEBOOK_FREE && SUBJECTS - counts[ADVICEBOOK_FREE] == ADVICEBOOK_KNOWN_MOST;
    advicebook_made made;
    tail.len = put_words(index, &event, text);
    event.figures.most_people_on_one_day = code % 8u;
    event.figures.people_known = (code / 8u + ADVICEBOOK_PEOPLE_FEW) % 4u;
    event.figures.cases = code / 32u % 4u;
    event.figures.cases_of = code == FEW ? 0 : 2;
    if (refused_for(&event.figures) != ADVICEBOOK_IS_NEW) wanted = refused_for(&event.figures);
    require(advicebook_may_ask(&box.book, &event, tail, head->time_us) == wanted);
    advicebook_book_on_found(&box.book, head, &event, tail);
    dropped += wanted == ADVICEBOOK_TOO_MANY_OPEN || wanted == ADVICEBOOK_BOOK_FULL ? 1u : 0u;
    refused += wanted == ADVICEBOOK_PEOPLE_TOO_FEW || wanted == ADVICEBOOK_BAD_FIGURES ? 1u : 0u;
    if (wanted != ADVICEBOOK_IS_NEW) return;
    made = advicebook_made_of(&event, tail, head->seq);
    advicebook_book_on_made(&box.book, head, &made, tail);
    if (replaces) forget_the_oldest(head->time_us);
    change(index, &(model){.number = head->seq, .state = ADVICEBOOK_OPEN});
}

static void answer(uint32_t index, const ev_head *head, uint8_t code) {
    advicebook_answered event = advicebook_bench_word(models[index].number, code % 5u);
    bool is_word = event.answer >= ADVICEBOOK_MAKE_A_REQUEST && event.answer <= ADVICEBOOK_NOT_NOW;
    bool taken = models[index].state == ADVICEBOOK_OPEN && is_word && code < 250;
    if (code >= 250) event.person = 0;
    if (event.answer == ADVICEBOOK_NOT_NOW && !ev_time_known(head)) taken = false;
    require((advicebook_request(&box.book, &event, head->time_us) != NULL) == (taken && event.answer == ADVICEBOOK_MAKE_A_REQUEST));
    advicebook_book_on_answered(&box.book, head, &event);
    refused += taken ? 0u : 1u;
    if (!taken) return;
    change(index, &(model){.number = event.number, .answered_us = head->time_us, .state = event.answer});
}

static void leave(uint32_t index, const ev_head *head, uint8_t code) {
    advicebook_gone event = {.number = models[index].number, .why = code % 4u};
    bool may_go = models[index].state == ADVICEBOOK_OPEN || models[index].state == ADVICEBOOK_MAKE_A_REQUEST;
    bool taken = may_go && (event.why == ADVICEBOOK_ELEMENT_GONE || event.why == ADVICEBOOK_USED_NOW);
    advicebook_book_on_gone(&box.book, head, &event);
    refused += taken ? 0u : 1u;
    if (taken) change(index, &(model){0});
}

static void crowd(uint32_t first, ev_head *head, uint8_t code) {
    for (uint32_t index = 0; index < CROWD; index++) {
        uint32_t subject = (first + index) % SUBJECTS;
        head->seq++;
        find(subject, head, FEW);
        head->seq++;
        if (code >= 64) answer(subject, head, code % 3u + 1u);
    }
}

static void check_entry(const advicebook_entry *entry) {
    core_str_t name = advicebook_element(entry);
    uint32_t index = 0;
    require(name.len == 3);
    for (size_t place = 0; place < name.len; place++) index = index * 10u + (uint32_t)(name.ptr[place] - '0');
    index += (entry->made.figures.project - 1u) * ELEMENTS;
    require(index < SUBJECTS && models[index].number == entry->made.number && models[index].state == entry->state);
    require(entry->state == ADVICEBOOK_OPEN ? entry->person == 0 : entry->person == ADVICEBOOK_BENCH_PERSON);
    require(entry->answered_us == models[index].answered_us);
}

static void check_book(void) {
    static const advicebook_entry *list[ADVICEBOOK_KNOWN_MOST];
    for (uint8_t state = ADVICEBOOK_MAKE_A_REQUEST; state <= ADVICEBOOK_OPEN; state++) {
        uint32_t count = advicebook_list(&box.book, state, list, ADVICEBOOK_KNOWN_MOST);
        require(count == counts[state]);
        for (uint32_t index = 0; index < count; index++) check_entry(list[index]);
    }
    require(counts[ADVICEBOOK_OPEN] <= ADVICEBOOK_OPEN_MOST);
    require(box.book.dropped == dropped && box.book.refused == refused);
}

static void one_op(const uint8_t *code, ev_head *head) {
    uint32_t index = (code[1] | (uint32_t)code[2] << 8) % SUBJECTS;
    uint8_t what = code[0] % OPS;
    int64_t known_us = head->time_us;
    head->seq++;
    if (code[0] >= 128) known_us += (int64_t)code[3] * advicebook_bench_day_us - (code[3] == ALMOST ? 1 : 0);
    head->time_us = known_us;
    if (code[3] == TIME_LOST) head->time_us = INT64_MIN;
    if (what < 3) find(index, head, code[3]);
    if (what == 3 || what == 4) answer(index, head, code[3]);
    if (what == 5) leave(index, head, code[3]);
    if (what > 5) crowd(index, head, code[3]);
    head->time_us = known_us;
}

static void fold_wild(const uint8_t *data, size_t size, const ev_head *head) {
    advicebook_made made;
    advicebook_found found;
    ev_bytes tail = {.bytes = data};
    if (size < sizeof made) return;
    memcpy(&made, data, sizeof made);
    found.figures = made.figures;
    tail.len = (uint32_t)size;
    advicebook_book_on_found(&box.book, head, &found, tail);
    advicebook_book_on_made(&box.book, head, &made, tail);
    made = advicebook_made_of(&found, tail, 1);
    advicebook_book_on_made(&box.book, head, &made, tail);
    require(advicebook_list(&box.book, ADVICEBOOK_OPEN, &(const advicebook_entry *){NULL}, 1) <= 1);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    ev_head head = {.time_us = advicebook_bench_t0};
    memset(&box, 0, sizeof box);
    memset(box.before, GUARD, sizeof box.before);
    memset(box.after, GUARD, sizeof box.after);
    memset(models, 0, sizeof models);
    memset(counts, 0, sizeof counts);
    counts[ADVICEBOOK_FREE] = SUBJECTS;
    dropped = 0;
    refused = 0;
    for (size_t place = 0; place + OP_BYTES <= size && place < (size_t)OPS_MOST * OP_BYTES; place += OP_BYTES) {
        one_op(data + place, &head);
        check_book();
    }
    fold_wild(data, size, &head);
    for (size_t index = 0; index < sizeof box.before; index++) require(box.before[index] == GUARD && box.after[index] == GUARD);
    return 0;
}
