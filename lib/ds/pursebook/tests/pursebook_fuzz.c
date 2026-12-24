#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/ds/pursebook/pursebook.h"

enum { RECORD = 5, STEPS = 128, PURSES = 6, RUNS = 12, NUMBERS = 70, PEOPLE = 4, PERIODS = 4, TIMES = 8, HALF = 128, LARGE_FROM = 248 };
enum { DAY_S = 86400, JANUARY = 20819, FEBRUARY = 20850, MARCH = 20878 };

typedef enum { NAME = 0, SAY, RESERVE, USE, USE_AGAIN, RELEASE, CALLS } call_kind;

typedef struct call {
    call_kind kind;
    pursebook_word word;
    pursebook_wish wish;
    pursebook_answer answer;
    uint64_t parent;
    uint32_t month;
} call;

typedef struct plain_run {
    uint64_t purse;
    uint64_t most;
    uint64_t spent;
    bool counted[NUMBERS + 1];
    bool ended;
} plain_run;

typedef struct plain_purse {
    uint64_t parent;
    uint64_t limit;
    uint64_t used;
    pursebook_period period;
    bool overrun;
    bool named;
} plain_purse;

static pursebook g_book;
static pursebook g_before;
static call g_calls[STEPS];
static uint32_t g_applied;
static uint32_t g_month;
static plain_run g_runs[RUNS + 1];
static plain_purse g_purses[PURSES + 1];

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

static uint64_t time_of(uint8_t detail, uint32_t *month) {
    static const uint32_t days[TIMES] = {JANUARY, JANUARY, FEBRUARY, FEBRUARY, MARCH, MARCH, 0, UINT32_MAX};
    static const uint32_t months[TIMES] = {1, 2, 2, 3, 3, 4, 0, 0};
    uint32_t place = detail % TIMES;
    uint64_t midnight = UINT64_C(1) * days[place] * DAY_S;
    *month = months[place];
    return place < TIMES - 2 && place % 2 == 0 ? midnight - 1u : midnight;
}

static call read_call(const uint8_t *record) {
    call now = {.kind = (call_kind)(record[0] % CALLS)};
    uint64_t purse = record[1] % (PURSES + 1);
    uint64_t run = record[2] % (RUNS + 1);
    uint64_t time_s = time_of(record[4], &now.month);
    now.parent = record[2] % (PURSES + 1);
    now.word = (pursebook_word){purse, amount_of(record[3]), time_s, record[2] % PEOPLE, (pursebook_period)(record[0] / CALLS % PERIODS)};
    now.wish = (pursebook_wish){run, purse, amount_of(record[3]), time_s};
    now.answer = (pursebook_answer){run, record[1] % (NUMBERS + 1), amount_of(record[3]), time_s};
    return now;
}

static pursebook_rc apply(pursebook *book, const call *now) {
    if (now->kind == NAME) return pursebook_name(book, now->word.purse, now->parent);
    if (now->kind == SAY) return pursebook_limit(book, &now->word);
    if (now->kind == RESERVE) return pursebook_reserve(book, &now->wish);
    if (now->kind == RELEASE) return pursebook_release(book, now->wish.run);
    return pursebook_use(book, &now->answer);
}

static uint64_t plain_left(const plain_run *run) {
    return run->ended || run->spent >= run->most ? 0 : run->most - run->spent;
}

static uint64_t plain_reserved(uint64_t purse) {
    uint64_t reserved = 0;
    for (uint32_t index = 1; index <= RUNS; index++) {
        const plain_run *run = &g_runs[index];
        if (run->purse != 0 && (run->purse == purse || g_purses[run->purse].parent == purse)) reserved += plain_left(run);
    }
    return reserved;
}

static bool plain_above(uint64_t purse) {
    uint64_t reserved = plain_reserved(purse);
    return plain_sum(g_purses[purse].used, reserved) > g_purses[purse].limit;
}

static bool plain_fits(uint64_t purse, uint64_t most) {
    uint64_t taken = plain_sum(g_purses[purse].used, plain_reserved(purse));
    return !g_purses[purse].overrun && plain_sum(taken, most) <= g_purses[purse].limit;
}

static void plain_turn(const call *now) {
    if (now->month <= g_month) return;
    g_month = now->month;
    for (uint32_t index = 1; index <= PURSES; index++) {
        if (g_purses[index].period == PURSEBOOK_MONTH) g_purses[index].used = 0;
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
    purse->limit = now->word.limit;
    purse->period = now->word.period;
    purse->overrun = false;
    require((answer == PURSEBOOK_APPLIED_AND_CLOSED) == plain_above(now->word.purse));
}

static void plain_reserve(const call *now, pursebook_rc answer) {
    uint64_t parent = g_purses[now->wish.purse].parent;
    plain_turn(now);
    require(answer == PURSEBOOK_APPLIED && now->wish.most != 0 && g_runs[now->wish.run].purse == 0);
    require(plain_fits(now->wish.purse, now->wish.most) && (parent == 0 || plain_fits(parent, now->wish.most)));
    g_runs[now->wish.run] = (plain_run){.purse = now->wish.purse, .most = now->wish.most};
}

static void plain_use(const call *now, pursebook_rc answer) {
    plain_run *run = &g_runs[now->answer.run];
    plain_purse *purse = &g_purses[run->purse];
    bool over = now->answer.amount > plain_left(run);
    plain_turn(now);
    require(run->purse != 0 && !run->counted[now->answer.number]);
    run->counted[now->answer.number] = true;
    run->spent = plain_sum(run->spent, now->answer.amount);
    purse->used = plain_sum(purse->used, now->answer.amount);
    if (purse->parent != 0) g_purses[purse->parent].used = plain_sum(g_purses[purse->parent].used, now->answer.amount);
    purse->overrun = purse->overrun || over;
    require((answer == PURSEBOOK_APPLIED_AND_CLOSED) == over);
}

static void plain_release(const call *now, pursebook_rc answer) {
    require(answer == PURSEBOOK_APPLIED && g_runs[now->wish.run].purse != 0 && !g_runs[now->wish.run].ended);
    g_runs[now->wish.run].ended = true;
}

static void enter_plainly(const call *now, pursebook_rc answer) {
    if (now->kind == NAME) plain_name(now, answer);
    else if (now->kind == SAY) plain_say(now, answer);
    else if (now->kind == RESERVE) plain_reserve(now, answer);
    else if (now->kind == RELEASE) plain_release(now, answer);
    else plain_use(now, answer);
}

static void check_refused(const call *now, pursebook_rc answer) {
    const plain_run *run = &g_runs[now->answer.run];
    bool use = now->kind == USE || now->kind == USE_AGAIN;
    require(memcmp(&g_book, &g_before, sizeof g_book) == 0);
    require((answer == PURSEBOOK_REPEATED) == (use && run->purse != 0 && run->counted[now->answer.number]));
    if (use) require(run->purse == 0 || answer == PURSEBOOK_REPEATED || now->answer.number == 0 || answer == PURSEBOOK_ANSWERS_MISSING);
    if (answer == PURSEBOOK_ANSWERS_MISSING) require(now->answer.number > PURSEBOOK_ANSWERS_AHEAD);
}

static void check_no_room(const call *now, pursebook_rc answer) {
    uint64_t purse = now->wish.purse;
    uint64_t parent = g_purses[purse].parent;
    if (now->kind != RESERVE || now->month > g_month || now->wish.most == 0) return;
    if (answer == PURSEBOOK_CLOSED) require(g_purses[purse].overrun || plain_above(purse));
    if (answer == PURSEBOOK_NO_ROOM) require(!plain_fits(purse, now->wish.most));
    if (answer == PURSEBOOK_PARENT_STOPS) require(plain_fits(purse, now->wish.most) && !plain_fits(parent, now->wish.most));
}

static void check_purse(uint64_t purse, const call *now) {
    pursebook_view view = pursebook_look(&g_book, purse, 0);
    bool above = plain_above(purse);
    pursebook_wish wish = {RUNS + 1, purse, 1, now->wish.time_s};
    if (!g_purses[purse].named) {
        require(view.state == PURSEBOOK_UNKNOWN);
        return;
    }
    require(view.limit == g_purses[purse].limit && view.used == g_purses[purse].used && view.reserved == plain_reserved(purse));
    require((view.state == PURSEBOOK_OPEN) == (!above && !g_purses[purse].overrun));
    if (view.state == PURSEBOOK_OPEN) return;
    require(view.room == 0 && (now->month > g_month || pursebook_reserve(&g_book, &wish) == PURSEBOOK_CLOSED));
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
        check_no_room(now, answer);
    }
    for (uint64_t purse = 1; purse <= PURSES; purse++) check_purse(purse, now);
}

static void start(void) {
    memset(&g_book, 0, sizeof g_book);
    memset(g_runs, 0, sizeof g_runs);
    memset(g_purses, 0, sizeof g_purses);
    g_applied = 0;
    g_month = 0;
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
    call now;
    start();
    for (size_t at = 0; at + RECORD <= size && g_applied < STEPS; at += RECORD) {
        now = read_call(data + at);
        step(&now);
    }
    check_again();
    return 0;
}
