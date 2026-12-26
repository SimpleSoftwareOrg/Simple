#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/mod/keyring/tests/keyring_bench.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { JOURNAL_REOPEN = 4194304, STEPS_MOST = 64, REFOLD_EVERY = 64, SEEDS = 12, NUMBERS = 64, YES_KEPT = 8, KEYS = 40, NAMES = 3 };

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
static uint32_t now_step;
static uint32_t added_step[KEYRING_OPENERS_MOST + 1];
static uint32_t used_step[KEYS + 1][NUMBERS];
static bool open_to_a_thief[KEYRING_LOGIN + 1][NAMES][NUMBERS];
static bool taken_out[KEYRING_OPENERS_MOST + 1];
static bool a_theft_was;
static bool late_after_a_theft[NAMES][NUMBERS];
static uint64_t last_number[KEYRING_OPENERS_MOST + 1];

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

static bool has_value(const keyring_key *row) {
    return row->action != KEYRING_REMOVED && row->action != KEYRING_MISSING_AT_START;
}

static uint8_t form_of(uint32_t key) {
    return key > KEYRING_OPENERS_MOST ? KEYRING_LOGIN : KEYRING_KEY;
}

static bool thief_opens(const keyring_key *row) {
    uint32_t value = 0;
    memcpy(&value, row->fingerprint, sizeof value);
    return open_to_a_thief[row->form][row->key % NAMES][value] || late_after_a_theft[row->key % NAMES][value];
}

static const keyring_key *key_before(uint16_t key) {
    for (uint32_t index = 0; index < before.keys.count; index++) {
        if (before.keys.rows[index].key == key) return &before.keys.rows[index];
    }
    return NULL;
}

static bool told_out_of_order(void) {
    const keyring_key *row = key_before(change.key);
    if (row == NULL || change.version == 0u) return false;
    if (change.action == KEYRING_REMOVED || change.action == KEYRING_MISSING_AT_START) return false;
    if (change.version > row->version) return change.version < row->newest;
    return !has_value(row) || change.version != row->version || memcmp(change.fingerprint, row->fingerprint, sizeof row->fingerprint) != 0;
}

static void note_a_late_value(void) {
    uint32_t value = 0;
    if (!told_out_of_order()) return;
    memcpy(&value, change.fingerprint, sizeof value);
    if (a_theft_was) late_after_a_theft[change.key % NAMES][value] = true;
    used_step[change.key][value] = now_step;
}

static void note_a_theft(void) {
    const keyring_opener *left = machine_left();
    if (left == NULL) return;
    taken_out[left->opener] = true;
    a_theft_was = true;
    for (uint32_t key = 1; key <= KEYS; key++) {
        for (uint32_t value = 0; value < NUMBERS; value++) {
            if (used_step[key][value] == 0u || used_step[key][value] < added_step[left->opener]) continue;
            open_to_a_thief[KEYRING_KEY][key % NAMES][value] = true;
            open_to_a_thief[KEYRING_LOGIN][key % NAMES][value] = true;
        }
    }
}

static void check_thief(void) {
    now_step++;
    note_a_late_value();
    note_a_theft();
    for (uint32_t index = 0; index < after.openers.count; index++) {
        uint32_t opener = after.openers.rows[index].opener;
        if (opener_in(&before.openers, opener) != NULL) continue;
        added_step[opener] = now_step;
        last_number[opener] = before.run.wanted_number > before.book.number ? before.run.wanted_number : before.book.number;
    }
    for (uint32_t index = 0; index < after.keys.count; index++) {
        const keyring_key *row = &after.keys.rows[index];
        uint32_t value = 0;
        memcpy(&value, row->fingerprint, sizeof value);
        if (!has_value(row)) continue;
        require(!thief_opens(row) || row->stale != 0u);
        used_step[row->key][value] = now_step;
    }
}

static bool is_a_thief(uint32_t opener, uint64_t number) {
    return taken_out[opener] && (opener_in(&before.openers, opener) == NULL || number <= last_number[opener]);
}

static void note_a_lock(uint64_t number, uint32_t openers) {
    bool thief = false;
    for (uint32_t opener = 1; opener <= KEYRING_OPENERS_MOST; opener++) {
        bool named = (openers >> (opener - 1u) & 1u) != 0u;
        if (named && is_a_thief(opener, number)) thief = true;
    }
    for (uint32_t key = 1; thief && form_of(key) == KEYRING_KEY; key++) {
        for (uint32_t value = 0; value < NUMBERS; value++) {
            if (used_step[key][value] != 0u) open_to_a_thief[KEYRING_KEY][key % NAMES][value] = true;
        }
    }
}

static void settle(void) {
    memcpy(&after, keyring_bench_state(), sizeof after);
    require(!evtest_kit_spoiled(keyring_bench_kit()));
    check_openers();
    check_lock();
    check_keys();
    check_thief();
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
    uint32_t pick = take(input, 8);
    uint16_t opener = pick < before.openers.count ? before.openers.rows[pick].opener : KEYRING_OPENERS_MOST;
    acts_accepted yes = keyring_bench_yes_out(opener, (take(input, 2) + 1u) & UINT8_MAX);
    if (yes.until_us > 0) require(keyring_bench_accept(&yes));
}

static void step_theft(reader *input) {
    step_out(input);
    settle();
    require(keyring_bench_tick());
}

static void step_let_in(reader *input) {
    keyring_opener_asked wish = keyring_bench_asking(KEYRING_MACHINE, take(input, 32) & UINT16_MAX, 0);
    acts_accepted yes;
    require(keyring_bench_ask(&wish, wish.machine));
    if (!keyring_bench_yes(&yes) || yes.until_us < 1) return;
    settle();
    require(keyring_bench_accept(&yes));
    settle();
    require(keyring_bench_tick());
}

static bool change_under_its_name(void) {
    static const char *const names[NAMES] = {"plain", "model", "other"};
    return keyring_bench_change_named(&change, names[change.key % NAMES]);
}

static void step_change(reader *input) {
    uint16_t key = (take(input, KEYS) + 1u) & UINT16_MAX;
    change = keyring_bench_changing(key, take(input, NUMBERS), (take(input, 6) + 1u) & UINT8_MAX);
    require(change_under_its_name());
}

static void step_value(reader *input) {
    static const uint8_t actions[] = {KEYRING_SET, KEYRING_SET, KEYRING_SET, KEYRING_BACK, KEYRING_RENEWED, KEYRING_FOUND_AT_START};
    static const uint16_t often[] = {1, 1, 4, 2, KEYS};
    uint16_t key = often[take(input, sizeof often / sizeof often[0])];
    change = keyring_bench_changing(key, take(input, 24), actions[take(input, sizeof actions)]);
    change.version = keyring_bench_key(key)->newest + 1u;
    require(change_under_its_name());
}

static void step_late(reader *input) {
    static const uint16_t often[] = {1, 4, 2, KEYS};
    uint16_t key = often[take(input, sizeof often / sizeof often[0])];
    uint32_t newest = keyring_bench_key(key)->version;
    uint32_t back = take(input, 4);
    change = keyring_bench_changing(key, take(input, 24), (take(input, KEYRING_FOUND_AT_START) + 1u) & UINT8_MAX);
    change.version = newest > back ? newest - back : 1u;
    require(change_under_its_name());
}

static void step_many_values(reader *input) {
    uint16_t key = take(input, 2) == 0u ? 1u : 4u;
    uint32_t count = take(input, 2 * KEYRING_VALUES_MOST);
    for (uint32_t value = 0; value < count; value++) {
        change = keyring_bench_changing(key, value, KEYRING_SET);
        change.version = keyring_bench_key(key)->newest + 1u;
        require(change_under_its_name());
        settle();
    }
}

static void step_old_copy(reader *input) {
    uint32_t version = take(input, 8) + 1u;
    require(keyring_bench_change(1, 0, KEYRING_MISSING_AT_START));
    settle();
    change = keyring_bench_changing(1, version, KEYRING_FOUND_AT_START);
    require(change_under_its_name());
}

static void step_forged(reader *input) {
    keyring_opener_removed removed = {.act = 1, .opener = (take(input, 8) + 1u) & UINT16_MAX, .why = (take(input, 3) + 1u) & UINT8_MAX};
    keyring_key_stale stale = {.version = take(input, NUMBERS), .key = (take(input, 40) + 1u) & UINT16_MAX, .opener = 1, .why = 1};
    require(keyring_bench_step(KEYRING_BENCH_OPENER_REMOVED, &removed, sizeof removed));
    settle();
    require(keyring_bench_step(KEYRING_BENCH_KEY_STALE, &stale, sizeof stale));
}

static uint64_t number_near(reader *input) {
    uint64_t number = before.run.wanted_number + take(input, 6);
    return number <= 2u ? 1u : number - 2u;
}

static void step_lock(reader *input) {
    uint32_t openers = take(input, 2) == 0u ? mask_of(&before.openers) : take(input, 64) + 1u;
    uint64_t number = take(input, 4) == 0u && before.book.number != 0u ? before.book.number : number_near(input);
    if (openers == 0u) openers = 1;
    require(keyring_bench_lock(number, openers));
    if (number > before.book.number || openers != before.book.openers) note_a_lock(number, openers);
    if (number <= before.book.number) require(memcmp(&before.book, &keyring_bench_state()->book, sizeof before.book) == 0);
    if (number == before.book.number && openers == before.book.openers) require(memcmp(&before, keyring_bench_state(), sizeof before) == 0);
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
    static void (*const steps[])(reader *) = {step_ask,    step_ask,        step_yes,  step_yes,  step_out,      step_change, step_change,
                                              step_forged, step_not_locked, step_copy, step_tick, step_tick,     step_start,  step_lock,
                                              step_lock,   step_theft,      step_let_in, step_value, step_value, step_value,  step_old_copy,
                                              step_many_values, step_late, step_late};
    change = (keyring_key_changed){.key = 0};
    steps[take(input, sizeof steps / sizeof steps[0])](input);
    settle();
}

static void open_again(bool ready) {
    starts = 1;
    kept_count = 0;
    memset(kept, 0, sizeof kept);
    now_step = 0;
    memset(added_step, 0, sizeof added_step);
    memset(used_step, 0, sizeof used_step);
    memset(open_to_a_thief, 0, sizeof open_to_a_thief);
    memset(taken_out, 0, sizeof taken_out);
    a_theft_was = false;
    memset(late_after_a_theft, 0, sizeof late_after_a_theft);
    memset(last_number, 0, sizeof last_number);
    require(ready ? keyring_bench_open_ready() : keyring_bench_open(false));
    memcpy(&before, keyring_bench_state(), sizeof before);
    opened = true;
}

static void check_refold(void) {
    require(evtest_kit_refold(keyring_bench_kit()) == EVTEST_OK);
    require(memcmp(&before, keyring_bench_state(), sizeof before) == 0);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    reader input = {.data = data, .size = size};
    if (!opened || size % 8u == 0u || keyring_bench_kit()->journal_used > JOURNAL_REOPEN) open_again(size % 16u != 0u);
    for (uint32_t index = 0; index < STEPS_MOST && input.position < input.size; index++) {
        move_time(&input);
        one_step(&input);
    }
    if (++runs % REFOLD_EVERY == 0u) check_refold();
    return 0;
}
