#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/ds/faultbook/faultbook.h"

enum { RECORD = 4, FACTS = 128, FAULTS = 12, KINDS = 4, CHECKS = 4, WHATS = 10, ANSWERS = 9, SEEN = 8, DAYS = 16, HALF = 128 };
enum { EXCUSED = 2, GUARDED = 3 };

static faultbook g_book;
static faultbook g_before;
static faultbook g_again;
static faultbook g_start;
static faultbook_fact g_facts[FACTS];
static uint32_t g_accepted;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static faultbook_fact fact_of(const uint8_t *record) {
    faultbook_fact fact = {.what = (faultbook_what)(record[0] % WHATS), .fault = record[1] % FAULTS};
    fact.earlier = record[2] < HALF ? 0 : record[2] % FAULTS;
    fact.kind = record[2] % KINDS;
    fact.writer = record[3] % KINDS;
    fact.check = record[2] % CHECKS;
    fact.yes = record[2] / CHECKS % 2;
    fact.tree[0] = record[3] / HALF;
    fact.day = record[3] % DAYS;
    fact.until_day = record[2] % DAYS;
    fact.seen = (faultbook_seen)(record[3] % SEEN);
    fact.answer = (faultbook_answer)(record[3] % ANSWERS);
    return fact;
}

static void check_guarded(const faultbook_fault *before, const faultbook_fault *row, const faultbook_fact *fact) {
    bool proven_late = fact->what == FAULTBOOK_PROVEN && before->how == FAULTBOOK_BY_EXCEPTION;
    require(row->control == FAULTBOOK_CONTROL_PROVEN && row->kind != 0 && row->answer != FAULTBOOK_NO_ANSWER);
    require(proven_late || fact->what == FAULTBOOK_ASKED_TO_CLOSE);
}

static void check_excused(const faultbook_fault *row, const faultbook_fact *fact) {
    require(fact->what == FAULTBOOK_ASKED_TO_CLOSE && row->control != FAULTBOOK_CONTROL_PROVEN);
    require(row->yes != 0 && fact->day < row->until_day);
}

static void check_closed(const faultbook_fault *before, const faultbook_fault *row, const faultbook_fact *fact) {
    require(fact->fault == row->fault && row->closed_day == fact->day && row->closing == g_book.closings);
    if (row->how == FAULTBOOK_BY_CONTROL) check_guarded(before, row, fact);
    else check_excused(row, fact);
}

static void check_opened_again(const faultbook_fault *before, const faultbook_fact *fact) {
    require(fact->what == FAULTBOOK_OPENED_AGAIN && fact->fault == before->fault);
    require(before->how == FAULTBOOK_BY_EXCEPTION && fact->day >= before->until_day);
}

static void check_control(const faultbook_fault *before, const faultbook_fault *row, const faultbook_fact *fact) {
    if (row->control == before->control) return;
    if (row->control == FAULTBOOK_CONTROL_NOT_ENOUGH) require(fact->what == FAULTBOOK_OPENED && fact->earlier != 0);
    else require(fact->fault == row->fault && before->how != FAULTBOOK_BY_CONTROL);
    if (row->control == FAULTBOOK_CONTROL_PROVEN) require(fact->what == FAULTBOOK_PROVEN);
}

static void check_row(uint32_t index, const faultbook_fact *fact) {
    const faultbook_fault *before = &g_before.faults[index];
    const faultbook_fault *row = &g_book.faults[index];
    if (index >= g_before.count) {
        require(fact->what == FAULTBOOK_OPENED && row->fault == fact->fault && row->how == FAULTBOOK_STANDS_OPEN);
        return;
    }
    require(row->fault == before->fault && row->earlier == before->earlier);
    check_control(before, row, fact);
    if (row->how == before->how) return;
    if (row->how == FAULTBOOK_STANDS_OPEN) check_opened_again(before, fact);
    else check_closed(before, row, fact);
}

static uint32_t faults_of(uint64_t kind) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < g_book.count; index++) count += g_book.faults[index].kind == kind ? 1 : 0;
    return count;
}

static void check_kinds(const faultbook_fact *fact, faultbook_rc rc) {
    const faultbook_kind *kind = faultbook_find_kind(&g_book, fact->kind);
    const faultbook_kind *before = faultbook_find_kind(&g_before, fact->kind);
    for (uint32_t index = 0; index < g_book.kind_count; index++) {
        require(g_book.kinds[index].faults == faults_of(g_book.kinds[index].kind));
    }
    if (fact->what != FAULTBOOK_KIND_NAMED) {
        require(rc == FAULTBOOK_YES);
        return;
    }
    require((rc == FAULTBOOK_ASKS_FOR_A_SWEEP) == (before != NULL && before->state != FAULTBOOK_SWEEP_WANTED));
    if (rc != FAULTBOOK_ASKS_FOR_A_SWEEP) return;
    require(kind->state == FAULTBOOK_SWEEP_WANTED && kind->sweep.faults[1] == fact->fault);
    require(kind->sweep.faults[0] == before->last_fault && kind->sweep.writers[0] == before->last_writer);
    require(kind->sweep.writers[1] == faultbook_find(&g_book, fact->fault)->writer);
}

static void step(const faultbook_fact *fact) {
    faultbook_rc rc;
    uint32_t held = 0;
    memcpy(&g_before, &g_book, sizeof g_before);
    rc = faultbook_apply(&g_book, fact);
    if (rc != FAULTBOOK_YES && rc != FAULTBOOK_ASKS_FOR_A_SWEEP) {
        require(memcmp(&g_book, &g_before, sizeof g_book) == 0);
        return;
    }
    for (uint32_t index = 0; index < g_book.count; index++) {
        check_row(index, fact);
        held += g_book.faults[index].how == FAULTBOOK_BY_CONTROL ? 0 : 1;
    }
    require(held == g_book.held);
    check_kinds(fact, rc);
    g_facts[g_accepted] = *fact;
    g_accepted++;
}

static void enter(uint64_t fault, faultbook_what what) {
    faultbook_fact fact = {.what = what, .fault = fault, .kind = 1, .check = 1, .yes = 1, .until_day = DAYS / 2};
    fact.seen = FAULTBOOK_SEEN_BY_READER;
    fact.answer = FAULTBOOK_NEW_CHECK;
    require(faultbook_apply(&g_start, &fact) <= FAULTBOOK_ASKS_FOR_A_SWEEP);
}

static void prepare(void) {
    if (g_start.count != 0) return;
    for (uint64_t fault = 1; fault <= GUARDED; fault++) {
        enter(fault, FAULTBOOK_OPENED);
        enter(fault, FAULTBOOK_KIND_NAMED);
        enter(fault, FAULTBOOK_ANSWER_CHOSEN);
    }
    enter(EXCUSED, FAULTBOOK_EXCUSED);
    enter(EXCUSED, FAULTBOOK_ASKED_TO_CLOSE);
    enter(GUARDED, FAULTBOOK_PROVEN);
    enter(GUARDED, FAULTBOOK_ASKED_TO_CLOSE);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    prepare();
    g_accepted = 0;
    memcpy(&g_book, &g_start, sizeof g_book);
    memcpy(&g_again, &g_start, sizeof g_again);
    for (size_t at = 0; at + RECORD <= size && g_accepted < FACTS; at += RECORD) {
        faultbook_fact fact = fact_of(data + at);
        step(&fact);
    }
    for (uint32_t index = 0; index < g_accepted; index++) (void)faultbook_apply(&g_again, &g_facts[index]);
    require(memcmp(&g_again, &g_book, sizeof g_book) == 0);
    return 0;
}
