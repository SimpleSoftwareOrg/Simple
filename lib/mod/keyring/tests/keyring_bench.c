#include <stddef.h>
#include <stdlib.h>
#include <string.h>

#include "lib/mod/keyring/tests/keyring_bench.h"
#include "lib/sim/testfit/testfit.h"

enum { AREA_BYTES = 262144, JOURNAL_BYTES = 8388608, STEP_BYTES = 65536, RECORD_BYTES = 4096, ACT_MINUTES = 600 };

const int64_t keyring_bench_t0 = 1798106400000000;

static _Alignas(8) unsigned char bench_area[AREA_BYTES];
static _Alignas(8) unsigned char bench_journal[JOURNAL_BYTES];
static _Alignas(8) unsigned char bench_record[RECORD_BYTES];
static _Alignas(16) keyring_scratch bench_scratch;
static keyring_state bench_state;
static evtest_kit kit;
static int64_t now_us;
static uint64_t last_act;

static const keyring_state alone_initial = {.choice = {.alone = 1}};

static const ev_entry *const bench_entries[] = {
    &keyring_key_changed_entry, &keyring_key_used_entry, &keyring_key_stale_entry, &keyring_opener_asked_entry,
    &keyring_opener_added_entry, &keyring_opener_removed_entry, &keyring_book_lock_wanted_entry, &keyring_book_locked_entry,
    &keyring_book_not_locked_entry, &keyring_book_copied_entry, &acts_asked_entry, &acts_ended_entry, &acts_accepted_entry,
    &clock_tick_entry, &clock_wake_entry};
static const ev_catalog *const bench_libraries[] = {&keyring_library, &acts_library, &clock_library};
static const ev_catalog bench_catalog = {.name = "bench.work", .scope = 1, .entries = bench_entries,
                                         .entry_count = sizeof bench_entries / sizeof bench_entries[0],
                                         .libraries = bench_libraries, .library_count = 3};
static const ev_instance bench_instance = {.module = &keyring_module, .state = &bench_state, .state_bytes = sizeof bench_state};
static const ev_instance alone_instance = {
    .module = &keyring_module, .state = &bench_state, .initial = &alone_initial, .state_bytes = sizeof bench_state};
static const ev_subsystem bench_subsystem = {.name = "work", .catalog = &bench_catalog, .instances = &bench_instance, .instance_count = 1};
static const ev_subsystem alone_subsystem = {.name = "work", .catalog = &bench_catalog, .instances = &alone_instance, .instance_count = 1};
static const ev_kind_ref bench_inputs[] = {
    {.kind = KEYRING_BENCH_KEY_CHANGED, .entry = &keyring_key_changed_entry},
    {.kind = KEYRING_BENCH_KEY_USED, .entry = &keyring_key_used_entry},
    {.kind = KEYRING_BENCH_KEY_STALE, .entry = &keyring_key_stale_entry},
    {.kind = KEYRING_BENCH_OPENER_ASKED, .entry = &keyring_opener_asked_entry},
    {.kind = KEYRING_BENCH_OPENER_ADDED, .entry = &keyring_opener_added_entry},
    {.kind = KEYRING_BENCH_OPENER_REMOVED, .entry = &keyring_opener_removed_entry},
    {.kind = KEYRING_BENCH_LOCK_WANTED, .entry = &keyring_book_lock_wanted_entry},
    {.kind = KEYRING_BENCH_LOCKED, .entry = &keyring_book_locked_entry},
    {.kind = KEYRING_BENCH_NOT_LOCKED, .entry = &keyring_book_not_locked_entry},
    {.kind = KEYRING_BENCH_COPIED, .entry = &keyring_book_copied_entry},
    {.kind = KEYRING_BENCH_ACT_ASKED, .entry = &acts_asked_entry},
    {.kind = KEYRING_BENCH_ACT_ENDED, .entry = &acts_ended_entry},
    {.kind = KEYRING_BENCH_ACT_ACCEPTED, .entry = &acts_accepted_entry},
    {.kind = KEYRING_BENCH_TICK, .entry = &clock_tick_entry},
};

static evtest_need bench_need(const evtest *bench, void *context, bool time_known) {
    const int64_t *time_us = context;
    clockwake_need need = keyring_need(evtest_state(bench, "keyring.agreed", NULL), time_known ? *time_us : INT64_MIN);
    return (evtest_need){.seconds = need.seconds, .data_time = need.data_time};
}

static const evtest_need_config bench_need_config = {
    .need = bench_need, .context = &now_us, .wake_selector = "keyring.run",
    .wake_offset = offsetof(keyring_run, wake_s), .tick_kind = KEYRING_BENCH_TICK, .wake_kind = KEYRING_BENCH_WAKE};

static bool open_on(const ev_subsystem *subsystem, bool judge_wakes) {
    evtest_config config = {.system_name = "bench", .subsystem = subsystem, .module = "keyring.ring", .area = bench_area,
                            .area_bytes = sizeof bench_area, .scratch = &bench_scratch, .scratch_bytes = sizeof bench_scratch};
    evtest_kit_config extra = {.journal = bench_journal, .journal_bytes = sizeof bench_journal, .step_bytes = STEP_BYTES,
                               .inputs = bench_inputs, .input_count = sizeof bench_inputs / sizeof bench_inputs[0],
                               .need = judge_wakes ? &bench_need_config : NULL};
    memset(&bench_state, 0, sizeof bench_state);
    now_us = keyring_bench_t0;
    last_act = 1000000;
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK && keyring_bench_start(1);
}

bool keyring_bench_open(bool judge_wakes) {
    return open_on(&bench_subsystem, judge_wakes);
}

bool keyring_bench_open_alone(void) {
    return open_on(&alone_subsystem, false);
}

bool keyring_bench_open_ready(void) {
    keyring_opener_asked first = keyring_bench_asking(KEYRING_MACHINE, 1, 0);
    keyring_opener_asked paper = keyring_bench_asking(KEYRING_PAPER, 0, 0);
    keyring_opener_asked second = keyring_bench_asking(KEYRING_MACHINE, 2, 0);
    return keyring_bench_open(false) && keyring_bench_let_in(&first, 1) == ACTS_DONE && keyring_bench_let_in(&paper, 2) == ACTS_DONE &&
           keyring_bench_let_in(&second, 3) == ACTS_DONE && bench_state.openers.count == 3u;
}

evtest_kit *keyring_bench_kit(void) {
    return &kit;
}

const keyring_state *keyring_bench_state(void) {
    return &bench_state;
}

int64_t keyring_bench_now(void) {
    return now_us;
}

void keyring_bench_at(int64_t time_us) {
    now_us = time_us;
}

bool keyring_bench_step(uint16_t kind, const void *payload, uint32_t length) {
    evtest_event event = {.kind = kind, .len = length, .payload = payload, .time_us = now_us};
    return evtest_kit_step(&kit, &event) == EVTEST_OK;
}

bool keyring_bench_start(uint64_t starts) {
    return evtest_kit_start(&kit, starts, now_us) == EVTEST_OK;
}

bool keyring_bench_tick(void) {
    clock_tick event = {.at_s = now_us < 0 ? 0u : testfit_signed_u32(now_us / KEYRING_BENCH_SECOND)};
    return keyring_bench_step(KEYRING_BENCH_TICK, &event, sizeof event);
}

keyring_opener_asked keyring_bench_asking(uint8_t kind, uint16_t machine, uint16_t replaces) {
    return (keyring_opener_asked){.person = KEYRING_BENCH_OWNER, .machine = machine, .replaces = replaces,
                                  .public_bytes = KEYRING_BENCH_PUBLIC, .name_bytes = KEYRING_BENCH_NAME, .kind = kind,
                                  .asker_class = KEYRING_ASKER_PERSON, .name_held = KEYRING_PLAIN};
}

void keyring_bench_public(uint32_t seed, char public_part[KEYRING_BENCH_PUBLIC]) {
    memset(public_part, 'q', KEYRING_BENCH_PUBLIC);
    for (uint32_t index = 0; index < 8u; index++) public_part[KEYRING_BENCH_PUBLIC - 1u - index] = "0123456789abcdef"[seed >> (index * 4u) & 15u];
}

bool keyring_bench_ask(const keyring_opener_asked *event, uint32_t seed) {
    char public_part[KEYRING_BENCH_PUBLIC];
    uint32_t length = sizeof *event;
    keyring_bench_public(seed, public_part);
    memcpy(bench_record, event, sizeof *event);
    memcpy(bench_record + length, public_part, sizeof public_part);
    memcpy(bench_record + length + sizeof public_part, "robin", KEYRING_BENCH_NAME);
    return keyring_bench_step(KEYRING_BENCH_OPENER_ASKED, bench_record, length + KEYRING_BENCH_PUBLIC + KEYRING_BENCH_NAME);
}

static acts_accepted yes_to(const acts_asked *asked, uint64_t act) {
    acts_accepted yes = {.until_us = now_us + (int64_t)ACT_MINUTES * KEYRING_BENCH_SECOND, .act = act, .reference = asked->reference,
                         .asker = asked->asker, .whose = asked->whose, .person = KEYRING_BENCH_OWNER, .kind = asked->kind,
                         .asker_class = asked->asker_class, .asking_part = asked->asking_part, .agreed = 1, .key = 1};
    memcpy(yes.subject_digest, asked->subject_digest, sizeof yes.subject_digest);
    return yes;
}

bool keyring_bench_yes(acts_accepted *yes) {
    for (uint32_t index = 0; index < evtest_output_count(&kit.bench); index++) {
        const unsigned char *payload = NULL;
        acts_asked asked;
        ev_head head;
        if (!evtest_output(&kit.bench, index, &head, &payload) || head.kind != KEYRING_BENCH_ACT_ASKED) continue;
        memcpy(&asked, payload, sizeof asked);
        *yes = yes_to(&asked, head.seq);
        return true;
    }
    return false;
}

acts_accepted keyring_bench_yes_out(uint16_t opener, uint8_t why) {
    const keyring_opener *row = keyring_bench_opener(opener);
    acts_asked asked = {.reference = ++last_act, .kind = ACTS_MACHINE_OUT, .asker_class = ACTS_ASKER_PERSON, .asking_part = ACTS_PART_KEYS};
    if (row != NULL && !keyring_out_digest(row, why, asked.subject_digest)) abort();
    return yes_to(&asked, last_act);
}

bool keyring_bench_accept(const acts_accepted *yes) {
    return keyring_bench_step(KEYRING_BENCH_ACT_ACCEPTED, yes, sizeof *yes);
}

uint32_t keyring_bench_agree(const acts_accepted *yes) {
    acts_ended ended = {.how = 0};
    if (!keyring_bench_accept(yes) || !keyring_bench_tick()) return 0;
    if (!keyring_bench_said(KEYRING_BENCH_ACT_ENDED, 0, &ended, sizeof ended)) return 0;
    return ended.act == yes->act && ended.reference == yes->reference ? ended.how : 0u;
}

uint32_t keyring_bench_let_in(const keyring_opener_asked *event, uint32_t seed) {
    acts_accepted yes;
    return keyring_bench_ask(event, seed) && keyring_bench_yes(&yes) ? keyring_bench_agree(&yes) : 0u;
}

uint32_t keyring_bench_take_out(uint16_t opener, uint8_t why) {
    acts_accepted yes = keyring_bench_yes_out(opener, why);
    return keyring_bench_agree(&yes);
}

keyring_key_changed keyring_bench_changing(uint16_t key, uint32_t version, uint8_t action) {
    keyring_key_changed event = {.person = KEYRING_BENCH_OWNER, .version = version, .key = key, .action = action,
                                 .form = key > KEYRING_OPENERS_MOST ? KEYRING_LOGIN : KEYRING_KEY,
                                 .name_bytes = KEYRING_BENCH_NAME, .name_held = KEYRING_PLAIN};
    if (action == KEYRING_REMOVED || action == KEYRING_MISSING_AT_START) return event;
    memcpy(event.fingerprint, &version, sizeof version);
    event.fingerprint[7] = 1;
    return event;
}

bool keyring_bench_change_named(const keyring_key_changed *event, const char *name) {
    uint32_t length = sizeof *event;
    memcpy(bench_record, event, sizeof *event);
    memcpy(bench_record + length, name, event->name_bytes);
    return keyring_bench_step(KEYRING_BENCH_KEY_CHANGED, bench_record, length + event->name_bytes);
}

bool keyring_bench_change_with(const keyring_key_changed *event) {
    return keyring_bench_change_named(event, "model");
}

bool keyring_bench_change(uint16_t key, uint32_t version, uint8_t action) {
    keyring_key_changed event = keyring_bench_changing(key, version, action);
    return keyring_bench_change_with(&event);
}

bool keyring_bench_use(uint16_t key, uint16_t place, uint32_t version, int64_t last_us) {
    keyring_key_used event = {.last_us = last_us, .times = 2, .version = version, .key = key, .place = place};
    return keyring_bench_step(KEYRING_BENCH_KEY_USED, &event, sizeof event);
}

static void digest_of(uint64_t number, uint8_t digest[KEYRING_DIGEST_BYTES]) {
    memset(digest, 0x5A, KEYRING_DIGEST_BYTES);
    memcpy(digest, &number, sizeof number);
}

bool keyring_bench_lock(uint64_t number, uint32_t openers) {
    keyring_book_locked event = {.number = number, .bytes = 100, .openers = openers};
    digest_of(number, event.digest);
    return keyring_bench_step(KEYRING_BENCH_LOCKED, &event, sizeof event);
}

bool keyring_bench_copy(uint64_t number, uint16_t machine) {
    keyring_book_copied event = {.number = number, .machine = machine};
    digest_of(number, event.digest);
    return keyring_bench_step(KEYRING_BENCH_COPIED, &event, sizeof event);
}

bool keyring_bench_not_locked(uint64_t number, uint8_t reason) {
    keyring_book_not_locked event = {.number = number, .reason = reason};
    return keyring_bench_step(KEYRING_BENCH_NOT_LOCKED, &event, sizeof event);
}

const keyring_key *keyring_bench_key(uint16_t key) {
    static const keyring_key none;
    for (uint32_t index = 0; index < bench_state.keys.count; index++) {
        if (bench_state.keys.rows[index].key == key) return &bench_state.keys.rows[index];
    }
    return &none;
}

const keyring_opener *keyring_bench_opener(uint16_t opener) {
    for (uint32_t index = 0; index < bench_state.openers.count; index++) {
        if (bench_state.openers.rows[index].opener == opener) return &bench_state.openers.rows[index];
    }
    return NULL;
}

static const unsigned char *payload_of(uint16_t kind, uint32_t which, ev_head *head) {
    uint32_t seen = 0;
    for (uint32_t index = 0; index < evtest_output_count(&kit.bench); index++) {
        const unsigned char *payload = NULL;
        if (!evtest_output(&kit.bench, index, head, &payload) || head->kind != kind) continue;
        if (seen == which) return payload;
        seen++;
    }
    return NULL;
}

uint32_t keyring_bench_count(uint16_t kind) {
    uint32_t found = 0;
    ev_head head;
    while (payload_of(kind, found, &head) != NULL) found++;
    return found;
}

bool keyring_bench_said(uint16_t kind, uint32_t which, void *event, uint32_t bytes) {
    ev_head head;
    const unsigned char *payload = payload_of(kind, which, &head);
    if (payload == NULL || head.len < bytes) return false;
    memcpy(event, payload, bytes);
    return true;
}

const char *keyring_bench_text(uint32_t *length) {
    static char text[512];
    ev_head head;
    const unsigned char *payload = payload_of(KEYRING_BENCH_ACT_ASKED, 0, &head);
    uint32_t fixed = sizeof(acts_asked);
    *length = 0;
    if (payload == NULL || head.len - fixed >= sizeof text) return "";
    *length = head.len - fixed;
    memcpy(text, payload + fixed, *length);
    text[*length] = 0;
    return text;
}
