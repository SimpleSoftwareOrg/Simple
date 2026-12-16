#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "apps/club/app/tests/club_worlds.h"
#include "ctest/ctest.h"
#include "systems/front/notify/alerts/alerts.h"
#include "systems/money/bank/payreq/payreq.h"
#include "systems/money/books/monthchange/monthchange.h"
#include "systems/money/books/monthcheck/monthcheck.h"
#include "systems/money/invoices/watch/watch.h"
#include "systems/outside/viva/viva_sync/viva_sync.h"
#include "systems/venue/staff/labourwatch/labourwatch.h"

enum { NUMBER_BYTES = 4, BYTE_BITS = 8, CLOSES_AT = 4, WORD_BITS = 64 };

typedef struct watchers {
    const alerts_list *list;
    const labourwatch_raises *labour;
    const payreq_raises *payreq;
    const watch_raises *watch;
    const monthcheck_raises *monthcheck;
    const monthchange_raises *monthchange;
    const viva_sync_sync *viva;
} watchers;

typedef struct watcher_case {
    const char *name;
    uint16_t first_kind;
    uint16_t last_kind;
    uint32_t adapter;
    bool (*holds)(uint16_t kind, const uint8_t *subject);
    uint32_t (*raised)(void);
    uint32_t expected[CLUB_WORLDS];
} watcher_case;

static watchers held;

static bool hold(void) {
    held.list = club_worlds_state("notify.list", sizeof *held.list);
    held.labour = club_worlds_state("staff.labourwatch_raises", sizeof *held.labour);
    held.payreq = club_worlds_state("bank.payreq_raises", sizeof *held.payreq);
    held.watch = club_worlds_state("invoices.watch_raises", sizeof *held.watch);
    held.monthcheck = club_worlds_state("books.monthcheck_raises", sizeof *held.monthcheck);
    held.monthchange = club_worlds_state("books.monthchange_raises", sizeof *held.monthchange);
    held.viva = club_worlds_state("viva.sync", sizeof *held.viva);
    return held.list != NULL && held.labour != NULL && held.payreq != NULL && held.watch != NULL && held.monthcheck != NULL &&
           held.monthchange != NULL && held.viva != NULL;
}

static uint32_t number_in(const uint8_t *subject) {
    uint32_t number = 0;
    for (uint32_t index = 0; index < NUMBER_BYTES; index++) number |= (uint32_t)subject[index] << (BYTE_BITS * index);
    return number;
}

static uint32_t bits_in(const uint64_t *words, uint32_t count) {
    uint32_t bits = 0;
    for (uint32_t place = 0; place < count * WORD_BITS; place++) bits += (uint32_t)(words[place / WORD_BITS] >> (place % WORD_BITS)) & 1u;
    return bits;
}

static bool labour_holds(uint16_t kind, const uint8_t *subject) {
    return labourwatch_raised(held.labour, kind, subject);
}

static uint32_t labour_raised(void) {
    return labourwatch_raised_count(held.labour);
}

static bool payreq_holds(uint16_t kind, const uint8_t *subject) {
    return payreq_raised(held.payreq, kind, number_in(subject));
}

static uint32_t payreq_count(void) {
    return bits_in(held.payreq->requests, PAYREQ_REQUEST_WORDS) + bits_in(held.payreq->nights, PAYREQ_NIGHT_WORDS);
}

static bool watch_holds(uint16_t kind, const uint8_t *subject) {
    (void)kind;
    return watch_raised(held.watch, number_in(subject));
}

static uint32_t watch_count(void) {
    return bits_in(held.watch->raised, WATCH_INVOICE_WORDS);
}

static bool monthcheck_holds(uint16_t kind, const uint8_t *subject) {
    return monthcheck_raised(held.monthcheck, kind, subject);
}

static uint32_t monthcheck_count(void) {
    return bits_in(held.monthcheck->raised, MONTHCHECK_RAISED_WORDS);
}

static bool monthchange_holds(uint16_t kind, const uint8_t *subject) {
    (void)kind;
    return monthchange_raised(held.monthchange, (int32_t)number_in(subject), subject[CLOSES_AT]);
}

static uint32_t monthchange_count(void) {
    return bits_in(held.monthchange->raised, MONTHCHANGE_RAISED_WORDS);
}

static bool viva_holds(uint16_t kind, const uint8_t *subject) {
    (void)kind;
    return viva_sync_raised(held.viva, (int32_t)number_in(subject + VIVA_SYNC_SUBJECT_NIGHT_AT));
}

static uint32_t viva_count(void) {
    return held.viva->n_raised;
}

static bool listed_for(const watcher_case *watcher, const alerts_record *record) {
    if (record == NULL || record->kind < watcher->first_kind || record->kind > watcher->last_kind) return false;
    return watcher->adapter == 0 || number_in(record->subject) == watcher->adapter;
}

static uint32_t listed(const watcher_case *watcher, uint32_t *missing) {
    uint32_t found = 0;
    *missing = 0;
    for (uint32_t number = 1; number <= alerts_count(held.list); number++) {
        const alerts_record *record = alerts_get(held.list, number);
        if (!listed_for(watcher, record)) continue;
        found++;
        *missing += watcher->holds(record->kind, record->subject) ? 0u : 1u;
    }
    return found;
}

static void check_world(ctest_t *test, const watcher_case *watcher, club_world world) {
    uint32_t missing = 0;
    uint32_t found = listed(watcher, &missing);
    if (missing != 0 || watcher->raised() != found || found != watcher->expected[world]) {
        fprintf(stderr, "%s in %s: %u listed, %u not held, %u held\n", watcher->name, club_worlds_name(world), (unsigned)found,
                (unsigned)missing, (unsigned)watcher->raised());
    }
    CHECK_EQ_U64(test, found, watcher->expected[world]);
    CHECK_EQ_U64(test, missing, 0);
    CHECK_EQ_U64(test, watcher->raised(), found);
}

static void check_watcher(ctest_t *test, const watcher_case *watcher) {
    for (uint32_t world = 0; world < CLUB_WORLDS; world++) {
        CHECK(test, club_worlds_replay((club_world)world));
        CHECK(test, hold());
        check_world(test, watcher, (club_world)world);
    }
}

static void t_labourwatch_holds_what_the_list_holds(ctest_t *test) {
    check_watcher(test, &(watcher_case){"labourwatch", NOTIFY_KIND_LABOUR_FINDING, NOTIFY_KIND_COVERAGE, 0, labour_holds,
                                        labour_raised, {0, 3, 0, 3, 0}});
}

static void t_payreq_holds_what_the_list_holds(ctest_t *test) {
    check_watcher(test, &(watcher_case){"payreq", NOTIFY_KIND_PAYMENT_OVERDUE, NOTIFY_KIND_CARD_GAP, 0, payreq_holds,
                                        payreq_count, {2, 1, 0, 1, 0}});
}

static void t_watch_holds_what_the_list_holds(ctest_t *test) {
    check_watcher(test, &(watcher_case){"watch", NOTIFY_KIND_INVOICE_UNPAID, NOTIFY_KIND_INVOICE_UNPAID, 0, watch_holds,
                                        watch_count, {1, 1, 0, 0, 0}});
}

static void t_monthcheck_holds_what_the_list_holds(ctest_t *test) {
    check_watcher(test, &(watcher_case){"monthcheck", NOTIFY_KIND_STATEMENT_MISSING, NOTIFY_KIND_MONTH_OPEN, 0,
                                        monthcheck_holds, monthcheck_count, {2, 0, 0, 0, 0}});
}

static void t_monthchange_holds_what_the_list_holds(ctest_t *test) {
    check_watcher(test, &(watcher_case){"monthchange", NOTIFY_KIND_CLOSED_CHANGED, NOTIFY_KIND_CLOSED_CHANGED, 0,
                                        monthchange_holds, monthchange_count, {1, 0, 0, 0, 0}});
}

static void t_viva_sync_holds_what_the_list_holds(ctest_t *test) {
    check_watcher(test, &(watcher_case){"viva_sync", NOTIFY_KIND_ADAPTER_FAILING, NOTIFY_KIND_ADAPTER_FAILING,
                                        VIVA_SYNC_ADAPTER, viva_holds, viva_count, {0, 0, 0, 0, 3}});
}

CTEST_SUITE("club_raised", {"labourwatch_holds_what_the_list_holds", t_labourwatch_holds_what_the_list_holds},
            {"payreq_holds_what_the_list_holds", t_payreq_holds_what_the_list_holds},
            {"watch_holds_what_the_list_holds", t_watch_holds_what_the_list_holds},
            {"monthcheck_holds_what_the_list_holds", t_monthcheck_holds_what_the_list_holds},
            {"monthchange_holds_what_the_list_holds", t_monthchange_holds_what_the_list_holds},
            {"viva_sync_holds_what_the_list_holds", t_viva_sync_holds_what_the_list_holds})
