#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/ds/pursebook/pursebook.h"

enum { RECORD = 5, STEPS = 128, PURSES = 6, RUNS = 12, NUMBERS = 70, PEOPLE = 4, PERIODS = 4, TIMES = 8, HALF = 128, LARGE_FROM = 248 };
enum { DAY_S = 86400, SECOND_US = 1000000, JANUARY = 20819, FEBRUARY = 20850, MARCH = 20878, NEVER_OVER = 9 };

typedef enum { NAME = 0, SAY, RESERVE, USE, USE_AGAIN, RELEASE, NOTE, CALLS } call_kind;

typedef struct call {
    call_kind kind;
    pursebook_word word;
    pursebook_wish wish;
    pursebook_answer answer;
    pursebook_bill bill;
    pursebook_end end;
    uint64_t parent;
    uint32_t month;
    uint32_t bill_month;
} call;

typedef struct plain_figure {
    uint64_t number;
    uint64_t amount;
    uint32_t month;
} plain_figure;

typedef struct plain_run {
    uint64_t purse;
    uint64_t most;
    plain_figure single[NUMBERS];
    plain_figure whole;
    uint64_t kept[PURSES + 1];
    uint32_t singles;
    uint32_t ended;
    bool had_job;
} plain_run;

typedef struct plain_purse {
    uint64_t parent;
    uint64_t limit;
    uint64_t billed;
    pursebook_period period;
    uint32_t since;
    bool too_large;
    bool overrun;
    bool named;
} plain_purse;

static pursebook g_book;
static pursebook g_before;
static call g_calls[STEPS + 2 * PURSES];
static uint32_t g_applied;
static uint32_t g_month;
static plain_run g_runs[RUNS + 1];
static plain_purse g_purses[PURSES + 1];
static pursebook_paid g_bills[STEPS + 2 * PURSES];
static uint32_t g_bill_count;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static uint64_t amount_of(uint8_t detail) {
    if (detail >= LARGE_FROM) return UINT64_MAX >> (detail - LARGE_FROM);
    return detail;
}

static uint64_t plain_sum(uint64_t left, uint64_t right) {
    return left > UINT64_MAX - right ? UINT64_MAX : left + right;
}

static uint64_t plain_rest(uint64_t left, uint64_t right) {
    return left > right ? left - right : 0;
}

static uint64_t time_of(uint8_t detail, uint32_t *month) {
    static const uint32_t days[TIMES] = {JANUARY, JANUARY, FEBRUARY, FEBRUARY, MARCH, MARCH, 0, UINT32_MAX};
    static const uint32_t months[TIMES] = {1, 2, 2, 3, 3, 4, 0, 0};
    uint32_t place = detail % TIMES;
    uint64_t midnight = UINT64_C(1) * days[place] * DAY_S;
    *month = months[place];
    return place < TIMES - 2 && place % 2 == 0 ? midnight - 1u : midnight;
}

static uint64_t until_of(uint8_t detail, uint32_t *month) {
    static const uint32_t days[] = {JANUARY, FEBRUARY, MARCH};
    uint32_t place = detail % TIMES;
    uint32_t later = place % 2;
    *month = place / 2 + 1 + later;
    if (place < TIMES - 2) return UINT64_C(1) * days[place / 2] * DAY_S * SECOND_US + later;
    *month = NEVER_OVER;
    return place == TIMES - 1 ? UINT64_MAX : 0;
}

static uint64_t number_of(uint8_t detail) {
    uint32_t number = detail % (NUMBERS + 2);
    return number > NUMBERS ? PURSEBOOK_WHOLE_RUN : number;
}

static call read_call(const uint8_t *record) {
    call now = {.kind = (call_kind)(record[0] % CALLS)};
    uint64_t purse = record[1] % (PURSES + 1);
    uint64_t run = record[2] % (RUNS + 1);
    uint64_t time_s = time_of(record[4], &now.month);
    uint64_t until_us = until_of(record[4] / TIMES, &now.bill_month);
    now.parent = record[2] % (PURSES + 1);
    now.word = (pursebook_word){purse, amount_of(record[3]), time_s, record[2] % PEOPLE, (pursebook_period)(record[0] / CALLS % PERIODS)};
    now.wish = (pursebook_wish){run, purse, amount_of(record[3]), time_s};
    now.answer = (pursebook_answer){run, number_of(record[1]), amount_of(record[3]), time_s};
    now.bill = (pursebook_bill){purse, record[2], amount_of(record[3]), until_us, time_s};
    now.end = (pursebook_end){run, time_s, record[1] % 2 == 1};
    return now;
}

static pursebook_rc apply(pursebook *book, const call *now) {
    if (now->kind == NAME) return pursebook_name(book, now->word.purse, now->parent);
    if (now->kind == SAY) return pursebook_limit(book, &now->word);
    if (now->kind == RESERVE) return pursebook_reserve(book, &now->wish);
    if (now->kind == RELEASE) return pursebook_release(book, &now->end);
    if (now->kind == NOTE) return pursebook_note(book, &now->bill);
    return pursebook_use(book, &now->answer);
}

static uint64_t singles_between(const plain_run *run, uint32_t from, uint32_t before) {
    uint64_t sum = 0;
    for (uint32_t index = 0; index < run->singles; index++) {
        const plain_figure *single = &run->single[index];
        if (single->month >= from && single->month < before) sum = plain_sum(sum, single->amount);
    }
    return sum;
}

static uint64_t plain_total(const plain_run *run) {
    return run->whole.number != 0 ? run->whole.amount : singles_between(run, 0, UINT32_MAX);
}

static uint64_t run_in(const plain_run *run, uint64_t purse) {
    uint32_t since = g_purses[purse].since;
    if (run->whole.number != 0) {
        uint64_t counted = plain_sum(singles_between(run, 0, since), run->kept[purse]);
        return run->whole.month < since ? 0 : plain_rest(run->whole.amount, counted);
    }
    if (run->singles == 0) return run->had_job && run->ended >= since ? run->most : 0;
    return singles_between(run, since, UINT32_MAX);
}

static bool pays_for(uint64_t purse, const plain_run *run) {
    return run->purse != 0 && (run->purse == purse || g_purses[run->purse].parent == purse);
}

static uint64_t plain_used(uint64_t purse) {
    uint64_t used = g_purses[purse].billed;
    if (g_purses[purse].too_large) return UINT64_MAX;
    for (uint32_t index = 1; index <= RUNS; index++) {
        if (pays_for(purse, &g_runs[index])) used = plain_sum(used, run_in(&g_runs[index], purse));
    }
    return used;
}

static uint64_t plain_reserved(uint64_t purse) {
    uint64_t reserved = 0;
    for (uint32_t index = 1; index <= RUNS; index++) {
        const plain_run *run = &g_runs[index];
        if (pays_for(purse, run) && run->ended == 0) reserved = plain_sum(reserved, plain_rest(run->most, plain_total(run)));
    }
    return reserved;
}

static bool plain_fits(uint64_t purse, uint64_t most) {
    uint64_t taken = plain_sum(plain_used(purse), plain_reserved(purse));
    return !g_purses[purse].overrun && plain_sum(taken, most) <= g_purses[purse].limit;
}

static pursebook_state plain_state(uint64_t purse) {
    uint64_t parent = g_purses[purse].parent;
    if (g_purses[purse].overrun) return PURSEBOOK_ABOVE_RESERVATION;
    if (!plain_fits(purse, 0)) return PURSEBOOK_ABOVE_LIMIT;
    return parent == 0 || plain_fits(parent, 0) ? PURSEBOOK_OPEN : PURSEBOOK_PARENT_CLOSED;
}

static void plain_turn(const call *now) {
    if (now->month <= g_month) return;
    g_month = now->month;
    for (uint32_t index = 1; index <= PURSES; index++) {
        if (g_purses[index].period != PURSEBOOK_MONTH) continue;
        g_purses[index].since = g_month;
        g_purses[index].billed = 0;
        g_purses[index].too_large = false;
    }
}

static void plain_name(const call *now, pursebook_rc answer) {
    require(answer == PURSEBOOK_APPLIED && now->word.purse != 0 && !g_purses[now->word.purse].named);
    require(now->parent == 0 || (g_purses[now->parent].named && g_purses[now->parent].parent == 0));
    g_purses[now->word.purse] = (plain_purse){.parent = now->parent, .named = true};
}

static void plain_say(const call *now, pursebook_rc answer) {
    plain_purse *purse = &g_purses[now->word.purse];
    require(purse->named && now->word.person != 0 && now->month != 0 && now->word.limit <= INT64_MAX);
    plain_turn(now);
    if (now->word.limit >= purse->limit && now->word.limit > plain_used(now->word.purse)) purse->overrun = false;
    purse->limit = now->word.limit;
    purse->period = now->word.period;
    require((answer == PURSEBOOK_APPLIED) == (plain_state(now->word.purse) == PURSEBOOK_OPEN));
}

static void plain_reserve(const call *now, pursebook_rc answer) {
    uint64_t parent = g_purses[now->wish.purse].parent;
    plain_turn(now);
    require(answer == PURSEBOOK_APPLIED && now->wish.most != 0 && g_runs[now->wish.run].purse == 0);
    require(plain_fits(now->wish.purse, now->wish.most) && (parent == 0 || plain_fits(parent, now->wish.most)));
    g_runs[now->wish.run].purse = now->wish.purse;
    g_runs[now->wish.run].most = now->wish.most;
}

static bool is_counted(const plain_run *run, uint64_t number) {
    if (run->whole.number != 0) return number != 0;
    for (uint32_t index = 0; index < run->singles; index++) {
        if (run->single[index].number == number) return true;
    }
    return false;
}

static void keep_reserved(plain_run *run) {
    if (!run->had_job || run->singles != 0) return;
    for (uint32_t index = 1; index <= PURSES; index++) run->kept[index] = g_purses[index].since > run->ended ? run->most : 0;
}

static void plain_use(const call *now, pursebook_rc answer) {
    plain_run *run = &g_runs[now->answer.run];
    plain_figure figure = {.number = now->answer.number, .amount = now->answer.amount};
    uint64_t before = plain_total(run);
    bool open;
    bool over;
    require(run->purse != 0 && figure.number != 0 && !is_counted(run, figure.number));
    plain_turn(now);
    figure.month = g_month;
    open = plain_state(run->purse) == PURSEBOOK_OPEN;
    keep_reserved(run);
    if (figure.number == PURSEBOOK_WHOLE_RUN) run->whole = figure;
    else run->single[run->singles++] = figure;
    over = plain_total(run) > before && plain_total(run) > run->most;
    if (over) g_purses[run->purse].overrun = true;
    require((answer == PURSEBOOK_APPLIED_AND_CLOSED) == (over || (open && plain_state(run->purse) != PURSEBOOK_OPEN)));
}

static void plain_release(const call *now, pursebook_rc answer) {
    plain_run *run = &g_runs[now->end.run];
    require(answer == PURSEBOOK_APPLIED && run->purse != 0 && run->ended == 0);
    plain_turn(now);
    run->ended = g_month;
    run->had_job = now->end.had_job;
}

static bool is_noted(const pursebook_bill *bill) {
    for (uint32_t index = 0; index < g_bill_count; index++) {
        if (g_bills[index].purse == bill->purse && g_bills[index].number == bill->number) return true;
    }
    return false;
}

static uint32_t bills_from(uint64_t number) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < g_bill_count; index++) count += g_bills[index].number >= number ? 1u : 0u;
    return count;
}

static void plain_bill(uint64_t purse, const call *now) {
    if (purse == 0 || (g_purses[purse].period == PURSEBOOK_MONTH && now->bill_month < g_month)) return;
    g_purses[purse].billed = plain_sum(g_purses[purse].billed, now->bill.amount);
}

static void plain_note(const call *now, pursebook_rc answer) {
    uint64_t purse = now->bill.purse;
    bool open;
    require(g_purses[purse].named && now->bill.number != 0 && !is_noted(&now->bill));
    plain_turn(now);
    open = plain_state(purse) == PURSEBOOK_OPEN;
    g_bills[g_bill_count] = (pursebook_paid){.purse = purse, .number = now->bill.number};
    g_bill_count++;
    plain_bill(purse, now);
    plain_bill(g_purses[purse].parent, now);
    require((answer == PURSEBOOK_APPLIED_AND_CLOSED) == (open && plain_state(purse) != PURSEBOOK_OPEN));
}

static void enter_plainly(const call *now, pursebook_rc answer) {
    static void (*const enter[CALLS])(const call *, pursebook_rc) = {
        plain_name, plain_say, plain_reserve, plain_use, plain_use, plain_release, plain_note};
    enter[now->kind](now, answer);
    for (uint32_t index = 1; index <= PURSES; index++) g_purses[index].too_large = plain_used(index) == UINT64_MAX;
}

static void check_refused_use(const call *now, pursebook_rc answer) {
    const plain_run *run = &g_runs[now->answer.run];
    bool counted = run->purse != 0 && is_counted(run, now->answer.number);
    require((answer == PURSEBOOK_REPEATED) == counted);
    require(run->purse == 0 || counted || now->answer.number == 0 || answer == PURSEBOOK_ANSWERS_MISSING);
    if (answer == PURSEBOOK_ANSWERS_MISSING) require(now->answer.number > PURSEBOOK_ANSWERS_AHEAD);
}

static void check_refused_note(const call *now, pursebook_rc answer) {
    bool noted = is_noted(&now->bill);
    if (now->bill.number == 0 || !g_purses[now->bill.purse].named) return;
    require(answer == PURSEBOOK_REPEATED ? noted : answer == PURSEBOOK_BILL_TOO_OLD);
    if (answer == PURSEBOOK_BILL_TOO_OLD) require(bills_from(now->bill.number) > PURSEBOOK_BILL_ROWS);
}

static void check_no_room(const call *now, pursebook_rc answer) {
    uint64_t purse = now->wish.purse;
    uint64_t parent = g_purses[purse].parent;
    if (now->month > g_month || now->wish.most == 0) return;
    if (answer == PURSEBOOK_CLOSED) require(!plain_fits(purse, 0));
    if (answer == PURSEBOOK_NO_ROOM) require(plain_fits(purse, 0) && !plain_fits(purse, now->wish.most));
    if (answer == PURSEBOOK_PARENT_STOPS) require(plain_fits(purse, now->wish.most) && !plain_fits(parent, now->wish.most));
}

static void check_refused(const call *now, pursebook_rc answer) {
    require(memcmp(&g_book, &g_before, sizeof g_book) == 0);
    if (now->kind == USE || now->kind == USE_AGAIN) check_refused_use(now, answer);
    if (now->kind == NOTE) check_refused_note(now, answer);
    if (now->kind == RESERVE) check_no_room(now, answer);
}

static void check_purse(uint64_t purse) {
    pursebook_view view = pursebook_look(&g_book, purse, 0);
    pursebook_wish wish = {RUNS + 1, purse, 1, 0};
    if (!g_purses[purse].named) {
        require(view.state == PURSEBOOK_UNKNOWN);
        return;
    }
    require(view.limit == g_purses[purse].limit && view.used == plain_used(purse) && view.reserved == plain_reserved(purse));
    require(view.state == plain_state(purse));
    if (view.state == PURSEBOOK_OPEN) return;
    require(view.room == 0 && pursebook_reserve(&g_book, &wish) != PURSEBOOK_APPLIED);
}

static void step(const call *now) {
    pursebook_rc answer;
    memcpy(&g_before, &g_book, sizeof g_before);
    answer = apply(&g_book, now);
    if (answer == PURSEBOOK_APPLIED || answer == PURSEBOOK_APPLIED_AND_CLOSED) {
        enter_plainly(now, answer);
        g_calls[g_applied] = *now;
        g_applied++;
    } else {
        check_refused(now, answer);
    }
    for (uint64_t purse = 1; purse <= PURSES; purse++) check_purse(purse);
}

static void start(void) {
    memset(&g_book, 0, sizeof g_book);
    memset(g_runs, 0, sizeof g_runs);
    memset(g_purses, 0, sizeof g_purses);
    g_applied = 0;
    g_month = 0;
    g_bill_count = 0;
    for (uint64_t purse = 1; purse < PURSES; purse++) {
        call name = {.kind = NAME, .word = {.purse = purse}, .parent = purse == 2 || purse == 3 ? 1 : 0};
        call say = {.kind = SAY, .month = 1};
        say.word = (pursebook_word){purse, HALF, UINT64_C(1) * JANUARY * DAY_S - 1u, 1, purse % 2 == 0 ? PURSEBOOK_ONCE : PURSEBOOK_MONTH};
        step(&name);
        if (purse < PURSES - 1) step(&say);
    }
}

static void check_again(void) {
    memcpy(&g_before, &g_book, sizeof g_before);
    memset(&g_book, 0, sizeof g_book);
    for (uint32_t index = 0; index < g_applied; index++) (void)apply(&g_book, &g_calls[index]);
    require(memcmp(&g_book, &g_before, sizeof g_book) == 0);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static call now;
    start();
    for (size_t at = 0; at + RECORD <= size && g_applied < STEPS; at += RECORD) {
        now = read_call(data + at);
        step(&now);
    }
    check_again();
    return 0;
}
