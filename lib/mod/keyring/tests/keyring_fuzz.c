#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/mod/keyring/tests/keyring_bench.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { JOURNAL_REOPEN = 4194304, STEPS_MOST = 32, REFOLD_EVERY = 64, SEEDS = 12, NUMBERS = 64, YES_KEPT = 8 };

typedef struct reader {
    const uint8_t *data;
    size_t size;
    size_t position;
} reader;

static keyring_state before;
static keyring_state after;
static acts_accepted kept[YES_KEPT];
static uint32_t kept_count;
static bool opened;
static uint64_t starts;
static uint32_t runs;
static keyring_key_changed change;

static void require(bool holds) {
    if (!holds) abort();
}

static uint32_t take(reader *input, uint32_t below) {
    uint32_t value = input->position < input->size ? input->data[input->position++] : 0u;
    return value % below;
}

static const keyring_opener *opener_in(const keyring_openers *openers, uint32_t opener) {
    for (uint32_t index = 0; index < openers->count; index++) {
        if (openers->rows[index].opener == opener) return &openers->rows[index];
    }
    return NULL;
}

static uint32_t count_kind(const keyring_openers *openers, uint32_t kind) {
    uint32_t found = 0;
    for (uint32_t index = 0; index < openers->count; index++) {
        if (openers->rows[index].kind == kind) found++;
    }
    return found;
}

static uint32_t mask_of(const keyring_openers *openers) {
    uint32_t mask = 0;
    for (uint32_t index = 0; index < openers->count; index++) mask |= UINT32_C(1) << (openers->rows[index].opener - 1u);
    return mask;
}

static bool was_agreed(const keyring_opener *row) {
    for (uint32_t index = 0; index < before.agreed.count; index++) {
        const acts_accepted *yes = &before.agreed.rows[index].accepted;
        for (uint32_t place = 0; place < before.waiting.count; place++) {
            const keyring_asked *asked = &before.waiting.rows[place];
            if (asked->act == yes->act && asked->asked == yes->reference && asked->public_bytes == row->public_bytes &&
                memcmp(asked->public_part, row->public_part, row->public_bytes) == 0 && asked->machine == row->machine) return true;
        }
    }
    return false;
}

static void check_opener(const keyring_opener *row) {
    const keyring_opener *old = opener_in(&before.openers, row->opener);
    require(opener_in(&after.openers, row->opener) == row);
    if (old == NULL || memcmp(old, row, sizeof *row) != 0) require(was_agreed(row));
}

static void check_openers(void) {
    uint32_t papers = count_kind(&after.openers, KEYRING_PAPER);
    require(after.openers.count <= KEYRING_OPENERS_MOST);
    require(after.waiting.count <= KEYRING_WAITING_MOST);
    require(papers <= 1u);
    require(papers >= count_kind(&before.openers, KEYRING_PAPER));
    if (count_kind(&before.openers, KEYRING_MACHINE) > 0u) require(count_kind(&after.openers, KEYRING_MACHINE) > 0u);
    for (uint32_t index = 0; index < after.openers.count; index++) check_opener(&after.openers.rows[index]);
}

static void check_lock(void) {
    keyring_lock lock = keyring_lock_of(&after.openers, &after.book, &after.run);
    uint32_t mask = mask_of(&after.openers);
    if (lock == KEYRING_LOCK_WAITS) require(after.run.wanted_openers == mask);
    if (lock == KEYRING_LOCK_DONE) require(after.book.openers == mask);
    require(memcmp(&after.keys.book, &after.book, sizeof after.book) == 0);
    if (after.agreed.count > 0u) require(after.run.wake_s > 0u);
}

static const keyring_opener *machine_left(void) {
    for (uint32_t index = 0; index < before.openers.count; index++) {
        const keyring_opener *row = &before.openers.rows[index];
        if (row->kind == KEYRING_MACHINE && opener_in(&after.openers, row->opener) == NULL) return row;
    }
    return NULL;
}

static void check_key(const keyring_key *old, const keyring_key *row) {
    if (old->copies == 0u && row->copies != 0u) require(row->in_book != 0u);
    if (old->stale == 0u || row->stale != 0u) return;
    require(change.key == row->key);
    require(change.action == KEYRING_SET);
    require(change.version > old->newest);
}

static bool was_gone_before(const keyring_key *row, const keyring_opener *left) {
    bool gone = row->action == KEYRING_REMOVED || row->action == KEYRING_MISSING_AT_START;
    return gone && row->changed_seq < left->added_seq;
}

static void check_keys(void) {
    const keyring_opener *left = machine_left();
    require(after.keys.count <= KEYRING_KEYS_MOST);
    require(after.keys.count >= before.keys.count);
    for (uint32_t index = 0; index < before.keys.count; index++) {
        const keyring_key *row = &after.keys.rows[index];
        check_key(&before.keys.rows[index], row);
        if (left != NULL && !was_gone_before(row, left)) require(row->stale != 0u);
    }
}

static void settle(void) {
    memcpy(&after, keyring_bench_state(), sizeof after);
    require(!evtest_kit_spoiled(keyring_bench_kit()));
    check_openers();
    check_lock();
    check_keys();
    before = after;
}

static void step_ask(reader *input) {
    uint8_t kind = take(input, 3) == 0u ? KEYRING_PAPER : KEYRING_MACHINE;
    keyring_opener_asked wish = keyring_bench_asking(kind, 0, 0);
    if (kind == KEYRING_MACHINE) wish.machine = take(input, 8) & UINT16_MAX;
    else wish.replaces = take(input, 7) & UINT16_MAX;
    wish.asker_class = (take(input, 3) + 1u) & UINT8_MAX;
    require(keyring_bench_ask(&wish, take(input, SEEDS)));
    if (keyring_bench_yes(&kept[kept_count % YES_KEPT])) kept_count++;
}

static void step_yes(reader *input) {
    uint32_t pick = take(input, YES_KEPT);
    acts_accepted yes = kept[pick];
    uint32_t spoil = take(input, 16);
    if (yes.act == 0u) return;
    if (spoil == 0u) yes.subject_digest[0] ^= 1u;
    if (spoil == 1u) yes.act++;
    if (spoil != 2u && keyring_bench_now() > 0) yes.until_us = keyring_bench_now() + (int64_t)600 * KEYRING_BENCH_SECOND;
    if (yes.until_us < 1) yes.until_us = keyring_bench_t0;
    require(keyring_bench_accept(&yes));
}

static void step_out(reader *input) {
    uint16_t opener = (take(input, 8) + 1u) & UINT16_MAX;
    acts_accepted yes = keyring_bench_yes_out(opener, (take(input, 2) + 1u) & UINT8_MAX);
    if (yes.until_us > 0) require(keyring_bench_accept(&yes));
}

static void step_change(reader *input) {
    uint16_t key = (take(input, 40) + 1u) & UINT16_MAX;
    change = keyring_bench_changing(key, take(input, NUMBERS), (take(input, 6) + 1u) & UINT8_MAX);
    require(keyring_bench_change_with(&change));
}

static void step_forged(reader *input) {
    keyring_opener_removed removed = {.act = 1, .opener = (take(input, 8) + 1u) & UINT16_MAX, .why = (take(input, 3) + 1u) & UINT8_MAX};
    keyring_key_stale stale = {.version = take(input, NUMBERS), .key = (take(input, 40) + 1u) & UINT16_MAX, .opener = 1, .why = 1};
    require(keyring_bench_step(KEYRING_BENCH_OPENER_REMOVED, &removed, sizeof removed));
    settle();
    require(keyring_bench_step(KEYRING_BENCH_KEY_STALE, &stale, sizeof stale));
}

static uint64_t number_near(reader *input) {
    uint64_t number = before.run.wanted_number + take(input, 4);
    return number == 0u ? 1u : number;
}

static void step_lock(reader *input) {
    uint32_t openers = take(input, 2) == 0u ? mask_of(&before.openers) : take(input, 64) + 1u;
    uint64_t number = take(input, 4) == 0u && before.book.number != 0u ? before.book.number : number_near(input);
    require(keyring_bench_lock(number, openers == 0u ? 1u : openers));
    if (number <= before.book.number) require(memcmp(&before, keyring_bench_state(), sizeof before) == 0);
}

static void step_copy(reader *input) {
    uint64_t number = take(input, 4) == 0u || before.book.number == 0u ? number_near(input) : before.book.number;
    require(keyring_bench_copy(number, take(input, 5) & UINT16_MAX));
}

static void step_not_locked(reader *input) {
    uint64_t number = number_near(input);
    require(keyring_bench_not_locked(number, (take(input, 6) + 1u) & UINT8_MAX));
}

static void step_tick(reader *input) {
    (void)input;
    require(keyring_bench_tick());
}

static void step_start(reader *input) {
    if (take(input, 4) == 0u) require(keyring_bench_start(++starts));
}

static void move_time(reader *input) {
    uint32_t pick = take(input, 64);
    int64_t now_us = keyring_bench_now() == INT64_MIN ? keyring_bench_t0 : keyring_bench_now();
    if (pick < 16u) now_us += (int64_t)take(input, 200) * 5 * KEYRING_BENCH_SECOND;
    if (pick >= 60u) now_us -= (int64_t)take(input, 200) * KEYRING_BENCH_SECOND;
    keyring_bench_at(pick == 63u ? INT64_MIN : now_us);
}

static void one_step(reader *input) {
    static void (*const steps[])(reader *) = {step_ask,  step_ask,  step_yes,        step_yes,  step_out,  step_change, step_change,
                                              step_forged, step_lock, step_not_locked, step_copy, step_tick, step_tick,   step_start};
    change = (keyring_key_changed){.key = 0};
    steps[take(input, sizeof steps / sizeof steps[0])](input);
    settle();
}

static void open_again(void) {
    starts = 1;
    kept_count = 0;
    memset(kept, 0, sizeof kept);
    require(keyring_bench_open(false));
    memcpy(&before, keyring_bench_state(), sizeof before);
    opened = true;
}

static void check_refold(void) {
    require(evtest_kit_refold(keyring_bench_kit()) == EVTEST_OK);
    require(memcmp(&before, keyring_bench_state(), sizeof before) == 0);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    reader input = {.data = data, .size = size};
    if (!opened || size % 32u == 0u || keyring_bench_kit()->journal_used > JOURNAL_REOPEN) open_again();
    for (uint32_t index = 0; index < STEPS_MOST && input.position < input.size; index++) {
        move_time(&input);
        one_step(&input);
    }
    if (++runs % REFOLD_EVERY == 0u) check_refold();
    return 0;
}
