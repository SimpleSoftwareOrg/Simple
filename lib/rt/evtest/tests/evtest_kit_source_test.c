#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evcontract/evsource.h"
#include "lib/rt/evtest/tests/chain.h"
#include "lib/rt/evtest/tests/rest.h"

enum { SOURCE_PARTS = CHAIN_LEFT | CHAIN_BOOK, SOURCE_FIRST = 900, SOURCE_OLDER = 7 };

static evtest_kit kit;
static uint32_t kept_used;
static chain_book_state kept_book;
static _Alignas(8) unsigned char kept_journal[CHAIN_JOURNAL_BYTES];

static evtest_rc fold_go(void) {
    chain_go order = {.act = CHAIN_ACT_QUIET, .arg = 0, .reserved = 0};
    evtest_event event = chain_event(CHAIN_GO, &order, sizeof order);
    return evtest_kit_fold(&kit, &event);
}

static void check_line(ctest_t *test, uint32_t index, uint16_t kind, uint64_t cause) {
    const chain_log *log = chain_log_of(&kit.bench);
    CHECK(test, log != NULL && log->count > index);
    if (log == NULL || log->count <= index) return;
    CHECK_EQ_U64(test, log->lines[index].kind, kind);
    CHECK_EQ_U64(test, log->lines[index].cause, cause);
}

static void keep_kit(void) {
    kept_used = kit.journal_used;
    memcpy(kept_journal, kit.extra.journal, kept_used);
    kept_book = chain_books[0];
}

static void check_kept(ctest_t *test) {
    CHECK_EQ_MEM(test, kit.extra.journal, kit.journal_used, kept_journal, kept_used);
    CHECK_EQ_MEM(test, &chain_books[0], sizeof kept_book, &kept_book, sizeof kept_book);
}

static uint64_t took_source(void) {
    const unsigned char *payload = NULL;
    rest_took took;
    ev_head head = {0};
    if (!evtest_output(&kit.bench, 0, &head, &payload) || head.kind != REST_TOOK) return UINT64_MAX;
    memcpy(&took, payload, sizeof took);
    head.cause = took.cause;
    return ev_source_seq(&head);
}

static void t_the_number_is_zero_until_it_is_set(ctest_t *test) {
    CHECK(test, chain_open(&kit, "chain.left", SOURCE_PARTS));
    CHECK_EQ_I64(test, fold_go(), EVTEST_OK);
    check_line(test, 0, CHAIN_GO, 0);
    evtest_set_source(&kit.bench, SOURCE_FIRST);
    CHECK_EQ_I64(test, fold_go(), EVTEST_OK);
    check_line(test, 1, CHAIN_GO, SOURCE_FIRST);
    evtest_set_source(&kit.bench, 0);
    CHECK_EQ_I64(test, chain_step_go(&kit, CHAIN_ACT_QUIET, 0), EVTEST_OK);
    check_line(test, 2, CHAIN_GO, 0);
    evtest_set_source(&kit.bench, SOURCE_FIRST);
    CHECK(test, chain_open(&kit, "chain.left", SOURCE_PARTS));
    CHECK_EQ_I64(test, fold_go(), EVTEST_OK);
    check_line(test, 0, CHAIN_GO, 0);
}

static void t_every_handler_and_fold_gets_the_number(ctest_t *test) {
    rest_note note = {.value = 5};
    evtest_event event = rest_event(REST_SENT, &note, sizeof note, 1000);
    CHECK(test, rest_open(&kit, "rest.taker", REST_TAKER));
    evtest_set_source(&kit.bench, SOURCE_FIRST);
    CHECK_EQ_I64(test, evtest_deliver(&kit.bench, &event), EVTEST_OK);
    CHECK_EQ_U64(test, took_source(), SOURCE_FIRST);
    CHECK_EQ_I64(test, evtest_kit_deliver(&kit, &event), EVTEST_OK);
    CHECK_EQ_U64(test, took_source(), SOURCE_FIRST);
    evtest_set_source(&kit.bench, SOURCE_OLDER);
    CHECK_EQ_I64(test, evtest_kit_step(&kit, &event), EVTEST_OK);
    CHECK_EQ_U64(test, took_source(), SOURCE_OLDER);
    CHECK(test, chain_open(&kit, "chain.left", SOURCE_PARTS));
    evtest_set_source(&kit.bench, SOURCE_OLDER);
    CHECK_EQ_I64(test, chain_step_go(&kit, CHAIN_ACT_HOP, 1), EVTEST_OK);
    check_line(test, 0, CHAIN_GO, SOURCE_OLDER);
    check_line(test, 1, CHAIN_HOP1, 1);
}

static void t_a_step_and_a_delivery_folded_whole_agree(ctest_t *test) {
    chain_go order = {.act = CHAIN_ACT_HOP, .arg = 2, .reserved = 0};
    evtest_event event = chain_event(CHAIN_GO, &order, sizeof order);
    event.stored = true;
    CHECK(test, chain_open(&kit, "chain.left", SOURCE_PARTS));
    evtest_set_source(&kit.bench, SOURCE_FIRST);
    CHECK_EQ_I64(test, evtest_kit_deliver(&kit, &event), EVTEST_OK);
    CHECK_EQ_I64(test, evtest_kit_fold_delivery(&kit, &event), EVTEST_OK);
    check_line(test, 0, CHAIN_GO, SOURCE_FIRST);
    keep_kit();
    CHECK(test, chain_open(&kit, "chain.left", SOURCE_PARTS));
    evtest_set_source(&kit.bench, SOURCE_FIRST);
    CHECK_EQ_I64(test, evtest_kit_step(&kit, &event), EVTEST_OK);
    check_kept(test);
}

static void t_a_refold_keeps_every_number(ctest_t *test) {
    CHECK(test, chain_open(&kit, "chain.left", SOURCE_PARTS));
    evtest_set_source(&kit.bench, SOURCE_FIRST);
    CHECK_EQ_I64(test, chain_step_go(&kit, CHAIN_ACT_HOP, 1), EVTEST_OK);
    evtest_set_source(&kit.bench, SOURCE_OLDER);
    CHECK_EQ_I64(test, fold_go(), EVTEST_OK);
    evtest_set_source(&kit.bench, 0);
    keep_kit();
    CHECK_EQ_I64(test, evtest_kit_refold(&kit), EVTEST_OK);
    check_kept(test);
    check_line(test, 0, CHAIN_GO, SOURCE_FIRST);
    check_line(test, 2, CHAIN_GO, SOURCE_OLDER);
}

static void t_a_refused_step_keeps_the_number_of_its_input(ctest_t *test) {
    CHECK(test, chain_open(&kit, "chain.left", SOURCE_PARTS));
    evtest_set_source(&kit.bench, SOURCE_FIRST);
    CHECK_EQ_I64(test, chain_step_go(&kit, CHAIN_ACT_QUIET, 0), EVTEST_OK);
    evtest_set_source(&kit.bench, SOURCE_OLDER);
    CHECK_EQ_I64(test, chain_step_go(&kit, CHAIN_ACT_UNDECLARED, 0), EVTEST_REFUSED);
    CHECK(test, !evtest_kit_spoiled(&kit));
    check_line(test, 0, CHAIN_GO, SOURCE_FIRST);
    check_line(test, 1, CHAIN_GO, SOURCE_OLDER);
    keep_kit();
    CHECK_EQ_I64(test, evtest_kit_refold(&kit), EVTEST_OK);
    check_kept(test);
}

static void t_a_runtime_event_has_no_number(ctest_t *test) {
    ev_step_refused refused = {.reason = EV_REFUSED_UNDECLARED_EMIT, .kind = CHAIN_GO, .at_seq = 1};
    evtest_event event = chain_event(EV_KIND_STEP_REFUSED, &refused, sizeof refused);
    const chain_tally *tally;
    CHECK(test, chain_open(&kit, "chain.left", SOURCE_PARTS));
    evtest_set_source(&kit.bench, SOURCE_FIRST);
    CHECK_EQ_I64(test, evtest_kit_fold(&kit, &event), EVTEST_OK);
    tally = chain_tally_of(&kit.bench);
    CHECK(test, tally != NULL && tally->refusals == 1 && tally->last_cause == 0);
    CHECK(test, rest_open(&kit, "rest.greeter", REST_GREETER));
    evtest_set_source(&kit.bench, SOURCE_FIRST);
    CHECK_EQ_I64(test, evtest_kit_start(&kit, 1, 1000), EVTEST_OK);
    CHECK(test, evtest_outputs_caused_by(&kit.bench, 1, 1000));
}

CTEST_SUITE("evtest_kit_source", {"the_number_is_zero_until_it_is_set", t_the_number_is_zero_until_it_is_set},
            {"every_handler_and_fold_gets_the_number", t_every_handler_and_fold_gets_the_number},
            {"a_step_and_a_delivery_folded_whole_agree", t_a_step_and_a_delivery_folded_whole_agree},
            {"a_refold_keeps_every_number", t_a_refold_keeps_every_number},
            {"a_refused_step_keeps_the_number_of_its_input", t_a_refused_step_keeps_the_number_of_its_input},
            {"a_runtime_event_has_no_number", t_a_runtime_event_has_no_number})
