#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/mod/notice/keep/tests/notice_keep_bench.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { JOURNAL_REOPEN = 8388608, STEPS_MOST = 24, REFOLD_EVERY = 64, PICKS = 10, THINGS = 40, KINDS_HERE = 7 };

typedef struct reader {
    const uint8_t *data;
    size_t size;
    size_t position;
} reader;

static const char *const titles[] = {"One", "Two", "bad \xFF", "Grüße"};
static const char *const choices[] = {"", "yes\nno\n", "yes\n", "yes"};
static bool opened;
static uint32_t now_s;
static uint32_t runs;

static void require(bool holds) {
    if (!holds) abort();
}

static uint32_t take(reader *input, unsigned bytes) {
    uint32_t value = 0;
    for (unsigned index = 0; index < bytes && input->position < input->size; index++) {
        value = value << 8 | input->data[input->position++];
    }
    return value;
}

static uint32_t time_near(reader *input) {
    static const uint32_t waits[] = {0, 1, 600, 601, 3600, 172800, 604800, 1};
    uint32_t pick = take(input, 1);
    if (pick == 0) return 0;
    if (pick == 1) return UINT32_MAX;
    if (pick == 2) return now_s - 86400;
    if (now_s < UINT32_MAX / 2 + 100000000) now_s += waits[pick % 8];
    return now_s;
}

static notice_keep_say drawn_request(reader *input) {
    uint32_t pick = take(input, 1);
    uint16_t kind = (take(input, 1) % KINDS_HERE + 1u) & UINT16_MAX;
    uint32_t thing = take(input, 1) % THINGS;
    uint64_t source = take(input, 1) + 1u;
    notice_keep_say say = keep_bench_says(kind, thing, source);
    if (pick % 3 == 0) {
        say = keep_bench_ends(kind, thing, source);
        say.over.source_system = (pick % 16 + 1u) & UINT8_MAX;
        return say;
    }
    say.raise.source_system = (pick % 16 + 1u) & UINT8_MAX;
    say.title = titles[take(input, 1) % 4];
    say.raise.choices = pick % 4 & UINT8_MAX;
    say.choices = choices[take(input, 1) % 4];
    say.raise.facts = take(input, 1) & NOTICE_FACTS_ALL;
    say.raise.proposal = take(input, 1) % 3 & UINT8_MAX;
    say.raise.until_s = take(input, 1) % 2 * now_s;
    return say;
}

static uint64_t number_near(reader *input) {
    return take(input, 2) % (keep_bench_state()->book.last_number + 2u) % UINT32_MAX + 1u;
}

static void step_follow(reader *input, uint32_t pick, uint32_t at_s) {
    int64_t time_us = keep_bench_us(at_s);
    uint8_t small = take(input, 1) & UINT8_MAX;
    notice_closed closed = {.number = number_near(input), .how = (small % 4 + 1u) & UINT8_MAX, .person = small};
    notice_answered answered = {.number = closed.number, .source = 1, .kind = 1, .change = small % 3 + 1u, .source_system = 1,
                                .choice = small % 6, .way = small % 4 + 1u};
    notice_handed handed = {.number = closed.number, .kind = 1, .change = 1, .step = small % 4 + 1u, .to_whom = small};
    notice_later later = {.number = closed.number, .person = small % 12 + 1u, .until_s = now_s + take(input, 3) + 1u};
    if (pick == 6) require(keep_bench_step(KEEP_BENCH_CLOSED, &closed, sizeof closed, time_us) == EVTEST_OK);
    if (pick == 7) require(keep_bench_step(KEEP_BENCH_ANSWERED, &answered, sizeof answered, time_us) == EVTEST_OK);
    if (pick == 8) require(keep_bench_step(KEEP_BENCH_HANDED, &handed, sizeof handed, time_us) == EVTEST_OK);
    if (pick == 9) require(keep_bench_step(KEEP_BENCH_LATER, &later, sizeof later, time_us) == EVTEST_OK);
}

static void draw_source(reader *input) {
    uint32_t back = take(input, 1);
    uint64_t next = keep_bench_next();
    keep_bench_from(back == 0 || back > next ? 0 : next + 1 - back);
}

static void one_step(reader *input) {
    uint32_t pick = take(input, 1) % PICKS;
    uint32_t at_s = time_near(input);
    uint32_t count = pick < 4 ? 1 : take(input, 1) % 9;
    draw_source(input);
    if (pick > 5) {
        step_follow(input, pick, at_s);
        return;
    }
    for (uint32_t index = 0; index < count; index++) notice_keep_sent[index] = drawn_request(input);
    if (count == 1) require(keep_bench_send(&notice_keep_sent[0], at_s));
    else require(keep_bench_many(count, at_s));
}

static void check_pair(const notice_row *row, const notice_row *other) {
    require(row->kept.number != other->kept.number);
    if (row->how != 0 || other->how != 0 || row->kept.raise.kind != other->kept.raise.kind) return;
    require(memcmp(row->kept.raise.subject, other->kept.raise.subject, sizeof row->kept.raise.subject) != 0);
}

static void check_book(void) {
    const notice_book *book = &keep_bench_state()->book;
    for (uint32_t place = 0; notice_book_next(book, &place); place++) {
        const notice_row *row = &book->rows[place];
        notice_texts texts;
        require(row->kept.number <= book->last_number && row->kept.change != 0 && row->kept.since_s != 0);
        require((row->how == 0) == (row->closed_s == 0) && notice_book_texts(book, place, &texts));
        for (uint32_t earlier = 0; earlier < place && earlier < 64; earlier++) {
            if (book->rows[earlier].kept.number != 0) check_pair(row, &book->rows[earlier]);
        }
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    reader input = {.data = data, .size = size};
    if (!opened || keep_bench_kit()->journal_used > JOURNAL_REOPEN) {
        require(keep_bench_open(false));
        now_s = KEEP_BENCH_T0;
        opened = true;
    }
    for (unsigned index = 0; index < STEPS_MOST && input.position < input.size; index++) {
        one_step(&input);
        require(!evtest_kit_spoiled(keep_bench_kit()));
        check_book();
    }
    if (++runs % REFOLD_EVERY == 0) require(keep_bench_replays());
    return 0;
}
