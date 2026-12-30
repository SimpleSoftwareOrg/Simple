#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/sharesplit/sharesplit.h"
#include "lib/ds/sharesplit/src/sharesplit_internal.h"

enum { DOUBLE_PRICE = 2 };

typedef struct sharesplit_sum {
    uint64_t list_price;
    uint64_t largest_price;
    uint32_t largest;
    uint32_t without_price;
} sharesplit_sum;

static bool sum_up(const sharesplit_question *question, sharesplit_sum *sum) {
    for (uint32_t index = 0; index < question->count; index++) {
        const sharesplit_run *run = &question->runs[index];
        if (!run->price_known) {
            sum->without_price++;
            continue;
        }
        if (run->list_price > SHARESPLIT_PRICE_MOST - sum->list_price) return false;
        sum->list_price += run->list_price;
        if (run->list_price <= sum->largest_price) continue;
        sum->largest_price = run->list_price;
        sum->largest = index;
    }
    return true;
}

static bool is_reset(const sharesplit_question *question) {
    return question->before_ppm >= question->after_ppm + SHARESPLIT_POINT_PPM;
}

static uint64_t rise_of(const sharesplit_question *question) {
    if (is_reset(question)) return question->after_ppm;
    return question->after_ppm > question->before_ppm ? question->after_ppm - question->before_ppm : 0;
}

static uint64_t explained_of(const sharesplit_book *book, uint64_t list_price, uint64_t rise_ppm) {
    sharesplit_expected twice = sharesplit_usual(book, DOUBLE_PRICE * list_price);
    if (list_price == 0) return 0;
    return twice.known && twice.share_ppm < rise_ppm ? twice.share_ppm : rise_ppm;
}

static void split(const sharesplit_question *question, const sharesplit_sum *sum, uint64_t explained_ppm, sharesplit_part *parts) {
    uint64_t left_ppm = explained_ppm;
    for (uint32_t index = 0; index < question->count; index++) {
        const sharesplit_run *run = &question->runs[index];
        bool shares = run->price_known && explained_ppm != 0;
        uint64_t share_ppm = shares ? explained_ppm * run->list_price / sum->list_price : 0;
        parts[index] = (sharesplit_part){run->run, share_ppm, run->price_known};
        left_ppm -= share_ppm;
    }
    if (left_ppm != 0) parts[sum->largest].share_ppm += left_ppm;
}

bool sharesplit_add(sharesplit_book *book, const sharesplit_question *question, sharesplit_part *parts, sharesplit_answer *answer) {
    sharesplit_sum sum = {0};
    uint64_t rise_ppm = 0;
    uint64_t explained_ppm = 0;
    if (question->before_ppm > SHARESPLIT_USED_MOST_PPM || question->after_ppm > SHARESPLIT_USED_MOST_PPM) return false;
    if (!sum_up(question, &sum)) return false;
    rise_ppm = rise_of(question);
    explained_ppm = explained_of(book, sum.list_price, rise_ppm);
    split(question, &sum, explained_ppm, parts);
    *answer = (sharesplit_answer){
        .rise_ppm = rise_ppm,
        .explained_ppm = explained_ppm,
        .not_explained_ppm = rise_ppm - explained_ppm,
        .runs_without_price = sum.without_price,
        .moved = rise_ppm != 0 || is_reset(question),
    };
    if (explained_ppm != 0 && sum.without_price == 0 && !is_reset(question)) sharesplit_enter(book, sum.list_price, explained_ppm);
    return true;
}
