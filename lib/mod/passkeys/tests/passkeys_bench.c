#include <stddef.h>
#include <string.h>

#include "lib/mod/passkeys/tests/passkeys_bench.h"
#include "lib/sim/testfit/testfit.h"

enum { AREA_BYTES = 65536, JOURNAL_BYTES = 4194304, STEP_BYTES = 32768, RECORD_BYTES = 1280 };

const int64_t passkeys_bench_t0 = 1798106400000000;
const int64_t passkeys_bench_day_us = (int64_t)PASSKEYS_BENCH_DAY_S * PASSKEYS_BENCH_SECOND;
const int64_t passkeys_bench_month_us = (int64_t)PASSKEYS_BENCH_DAY_S * PASSKEYS_BENCH_SECOND * 30;

static _Alignas(8) unsigned char bench_area[AREA_BYTES];
static _Alignas(8) unsigned char bench_journal[JOURNAL_BYTES];
static _Alignas(16) passkeys_sessions bench_scratch;
static passkeys_state bench_state;
static evtest_kit kit;

static const ev_entry *const bench_entries[] = {
    &passkeys_added_entry,          &passkeys_used_entry,         &passkeys_refused_entry,       &passkeys_removed_entry,
    &passkeys_session_opened_entry, &passkeys_session_kept_entry, &passkeys_session_ended_entry, &people_person_removed_entry,
    &clock_tick_entry,              &clock_wake_entry};
static const ev_catalog *const bench_libraries[] = {&passkeys_library, &people_library, &clock_library};
static const ev_catalog bench_catalog = {.name = "bench.work", .scope = 1, .entries = bench_entries,
                                         .entry_count = sizeof bench_entries / sizeof bench_entries[0],
                                         .libraries = bench_libraries, .library_count = 3};
static const ev_instance bench_instance = {
    .module = &passkeys_module, .state = &bench_state, .state_bytes = sizeof bench_state};
static const ev_subsystem bench_subsystem = {
    .name = "work", .catalog = &bench_catalog, .instances = &bench_instance, .instance_count = 1};
static const ev_kind_ref bench_inputs[] = {
    {.kind = PASSKEYS_BENCH_ADDED, .entry = &passkeys_added_entry},
    {.kind = PASSKEYS_BENCH_USED, .entry = &passkeys_used_entry},
    {.kind = PASSKEYS_BENCH_REFUSED, .entry = &passkeys_refused_entry},
    {.kind = PASSKEYS_BENCH_REMOVED, .entry = &passkeys_removed_entry},
    {.kind = PASSKEYS_BENCH_OPENED, .entry = &passkeys_session_opened_entry},
    {.kind = PASSKEYS_BENCH_KEPT, .entry = &passkeys_session_kept_entry},
    {.kind = PASSKEYS_BENCH_ENDED, .entry = &passkeys_session_ended_entry},
    {.kind = PASSKEYS_BENCH_PERSON_REMOVED, .entry = &people_person_removed_entry},
    {.kind = PASSKEYS_BENCH_TICK, .entry = &clock_tick_entry},
};

static int64_t need_time;

static evtest_need bench_need(const evtest *bench, void *context, bool time_known) {
    const int64_t *now_us = context;
    const passkeys_sessions *sessions = evtest_state(bench, "passkeys.sessions", NULL);
    evtest_need judged = {.seconds = 0, .data_time = false};
    clockwake_need need;
    if (sessions == NULL) return judged;
    need = passkeys_need(sessions, time_known ? *now_us : INT64_MIN);
    judged.seconds = need.seconds;
    judged.data_time = need.data_time;
    return judged;
}

static const evtest_need_config bench_need_config = {
    .need = bench_need, .context = &need_time, .wake_selector = "passkeys.clock",
    .wake_offset = offsetof(passkeys_clock, wake_s), .tick_kind = PASSKEYS_BENCH_TICK, .wake_kind = PASSKEYS_BENCH_WAKE};

bool passkeys_bench_open(bool judge_wakes) {
    evtest_config config = {.system_name = "bench", .subsystem = &bench_subsystem, .module = "passkeys.book",
                            .area = bench_area, .area_bytes = sizeof bench_area, .scratch = &bench_scratch,
                            .scratch_bytes = sizeof bench_scratch};
    evtest_kit_config extra = {.journal = bench_journal, .journal_bytes = sizeof bench_journal, .step_bytes = STEP_BYTES,
                               .inputs = bench_inputs, .input_count = sizeof bench_inputs / sizeof bench_inputs[0],
                               .need = judge_wakes ? &bench_need_config : NULL};
    memset(&bench_state, 0, sizeof bench_state);
    need_time = passkeys_bench_t0;
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

evtest_kit *passkeys_bench_kit(void) {
    return &kit;
}

const passkeys_keys *passkeys_bench_keys(void) {
    return evtest_state(&kit.bench, "passkeys.keys", NULL);
}

const passkeys_sessions *passkeys_bench_sessions(void) {
    return evtest_state(&kit.bench, "passkeys.sessions", NULL);
}

uint32_t passkeys_bench_wake_s(void) {
    const passkeys_clock *clock = evtest_state(&kit.bench, "passkeys.clock", NULL);
    return clock == NULL ? 0u : clock->wake_s;
}

evtest_rc passkeys_bench_step(uint16_t kind, const void *payload, uint32_t length, int64_t time_us) {
    evtest_event event = {.kind = kind, .len = length, .payload = payload, .time_us = time_us};
    need_time = time_us;
    return evtest_kit_step(&kit, &event);
}

passkeys_id passkeys_bench_id(uint32_t number) {
    static uint8_t bytes[PASSKEYS_BENCH_ID_BYTES];
    memset(bytes, 0x5A, sizeof bytes);
    memcpy(bytes, &number, sizeof number);
    return (passkeys_id){.bytes = bytes, .length = sizeof bytes};
}

passkeys_added passkeys_bench_adding(uint32_t key, uint32_t person) {
    return (passkeys_added){.key = key, .person = person, .how = PASSKEYS_BY_INVITE, .name_held = PASSKEYS_PLAIN,
                            .counter = 1};
}

evtest_rc passkeys_bench_add_with(const passkeys_added *event, passkeys_id key_id, const char *name) {
    static _Alignas(8) unsigned char record[RECORD_BYTES];
    passkeys_added fixed = *event;
    fixed.id_bytes = testfit_u16(key_id.length);
    fixed.name_bytes = testfit_u16(strlen(name));
    memcpy(record, &fixed, sizeof fixed);
    memcpy(record + sizeof fixed, key_id.bytes, fixed.id_bytes);
    memcpy(record + sizeof fixed + fixed.id_bytes, name, fixed.name_bytes);
    return passkeys_bench_step(PASSKEYS_BENCH_ADDED, record, (sizeof fixed + fixed.id_bytes + fixed.name_bytes) & UINT32_MAX,
                               passkeys_bench_t0);
}

bool passkeys_bench_add(uint32_t key, uint32_t person) {
    passkeys_added event = passkeys_bench_adding(key, person);
    uint32_t before = passkeys_bench_keys()->count;
    return passkeys_bench_add_with(&event, passkeys_bench_id(key), "phone") == EVTEST_OK &&
           passkeys_bench_keys()->count == before + 1u;
}

bool passkeys_bench_remove(uint32_t key, uint32_t person, uint8_t why) {
    passkeys_removed event = {.key = key, .person = person, .by_person = person, .why = why};
    return passkeys_bench_step(PASSKEYS_BENCH_REMOVED, &event, sizeof event, passkeys_bench_t0) == EVTEST_OK;
}

bool passkeys_bench_refuse(uint32_t key, uint32_t times, int64_t time_us) {
    passkeys_refused event = {.key = key, .times = times, .reason = PASSKEYS_BAD_SIGNATURE, .purpose = PASSKEYS_FOR_SIGN_IN};
    return passkeys_bench_step(PASSKEYS_BENCH_REFUSED, &event, sizeof event, time_us) == EVTEST_OK;
}

bool passkeys_bench_sign_in_until(uint32_t session, uint32_t key, int64_t time_us, int64_t until_us) {
    const passkeys_key *row = passkeys_key_of(passkeys_bench_keys(), key);
    passkeys_session_opened event = {.until_us = until_us, .session = session, .key = key, .kind = PASSKEYS_BROWSER,
                                     .person = row == NULL ? 1u : row->person};
    memset(event.token_digest, (int)(session & 255u), sizeof event.token_digest);
    return passkeys_bench_step(PASSKEYS_BENCH_OPENED, &event, sizeof event, time_us) == EVTEST_OK;
}

bool passkeys_bench_sign_in(uint32_t session, uint32_t key, int64_t time_us) {
    return passkeys_bench_sign_in_until(session, key, time_us, time_us + passkeys_bench_month_us) &&
           passkeys_bench_signed_in(session);
}

bool passkeys_bench_keep(uint32_t session, int64_t until_us, int64_t time_us) {
    passkeys_session_kept event = {.until_us = until_us, .session = session};
    return passkeys_bench_step(PASSKEYS_BENCH_KEPT, &event, sizeof event, time_us) == EVTEST_OK;
}

bool passkeys_bench_end(uint32_t session, uint8_t how) {
    passkeys_session_ended event = {.session = session, .how = how};
    return passkeys_bench_step(PASSKEYS_BENCH_ENDED, &event, sizeof event, passkeys_bench_t0) == EVTEST_OK;
}

bool passkeys_bench_remove_person(uint32_t person) {
    people_person_removed event = {.person = person, .by_person = 1, .why = PEOPLE_TAKEN_OUT};
    return passkeys_bench_step(PASSKEYS_BENCH_PERSON_REMOVED, &event, sizeof event, passkeys_bench_t0) == EVTEST_OK;
}

bool passkeys_bench_tick(int64_t time_us) {
    clock_tick event = {.at_s = time_us < 0 ? 0u : testfit_signed_u32(time_us / PASSKEYS_BENCH_SECOND)};
    return passkeys_bench_step(PASSKEYS_BENCH_TICK, &event, sizeof event, time_us) == EVTEST_OK;
}

bool passkeys_bench_signed_in(uint32_t session) {
    return passkeys_session_of(passkeys_bench_sessions(), session) != NULL;
}

uint32_t passkeys_bench_said(uint32_t session) {
    for (uint32_t index = 0; index < evtest_output_count(&kit.bench); index++) {
        const unsigned char *payload = NULL;
        passkeys_session_ended ended;
        ev_head head;
        if (!evtest_output(&kit.bench, index, &head, &payload) || head.kind != PASSKEYS_BENCH_ENDED) continue;
        memcpy(&ended, payload, sizeof ended);
        if (ended.session == session) return ended.how;
    }
    return 0;
}

uint32_t passkeys_bench_count(uint16_t kind) {
    uint32_t found = 0;
    for (uint32_t index = 0; index < evtest_output_count(&kit.bench); index++) {
        ev_head head;
        if (evtest_output(&kit.bench, index, &head, NULL) && head.kind == kind) found++;
    }
    return found;
}
