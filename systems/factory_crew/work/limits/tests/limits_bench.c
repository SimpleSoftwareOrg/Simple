#include "systems/factory_crew/work/limits/tests/limits_bench.h"

#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/sim/testfit/testfit.h"

enum { AREA_BYTES = 262144, JOURNAL_BYTES = 8388608, STEP_BYTES = 65536, MILLIS = 1000, KINDS = 64, HASH_FILL = 0x5C };

static const int64_t start_us = INT64_C(1700000000000000);

static evtest_kit kit;
static limits_state state;
static int64_t now_us;
static uint64_t starts;
static uint64_t blobs;
static uint32_t totals[KINDS];
static char table[BENCH_TABLE_BYTES];
static size_t table_bytes;
static uint32_t table_lines;
static _Alignas(8) unsigned char area[AREA_BYTES];
static _Alignas(8) unsigned char scratch[LIMITS_BOOK_BYTES];
static _Alignas(8) unsigned char journal[JOURNAL_BYTES];

static const ev_instance instances[] = {{.module = &limits_module, .state = &state, .state_bytes = sizeof state}};
static const ev_subsystem subsystem = {
    .name = "work", .catalog = &crew_work_catalog, .instances = instances, .instance_count = 1};
static const ev_kind_ref inputs[] = {
    {CREW_KIND_ASKED, &crew_asked_entry},
    {CREW_KIND_ACCOUNT_ADDED, &crew_account_added_entry},
    {CREW_KIND_ACCOUNT_CHANGED, &crew_account_changed_entry},
    {CREW_KIND_SEAT_ENDED, &crew_seat_ended_entry},
    {CREW_KIND_PROC_OUTPUT_STORED, &proc_output_stored_entry},
    {CREW_KIND_CLOCK_TICK, &clock_tick_entry},
};

static void hash_of(uint64_t blob, uint8_t *hash) {
    memset(hash, HASH_FILL, PROC_HASH_BYTES);
    memcpy(hash, &blob, sizeof blob);
}

static const unsigned char *blob_of(void *context, const unsigned char *hash, uint32_t *bytes) {
    uint8_t newest[PROC_HASH_BYTES];
    (void)context;
    hash_of(blobs, newest);
    *bytes = 0;
    if (memcmp(newest, hash, sizeof newest) != 0) return NULL;
    *bytes = testfit_u32(table_bytes);
    return (const unsigned char *)table;
}

static evtest_need need_now(const evtest *bench, void *context, bool time_known) {
    clockwake_need need = limits_need(&state.book, now_us);
    (void)bench;
    (void)context;
    (void)time_known;
    return (evtest_need){.seconds = need.seconds, .data_time = need.data_time};
}

static const evtest_need_config wakes = {
    .need = need_now, .wake_selector = "work.limits", .wake_offset = offsetof(limits_book, wake_s),
    .tick_kind = CREW_KIND_CLOCK_TICK, .wake_kind = CREW_KIND_CLOCK_WAKE};

bool limits_bench_open(void) {
    evtest_config config = {.system_name = "crew", .subsystem = &subsystem, .module = "work.limits", .area = area,
                            .area_bytes = sizeof area, .scratch = scratch, .scratch_bytes = sizeof scratch,
                            .system_number = 1};
    evtest_kit_config extra = {.journal = journal, .journal_bytes = sizeof journal, .step_bytes = STEP_BYTES,
                               .inputs = inputs, .input_count = sizeof inputs / sizeof inputs[0], .blobs = blob_of,
                               .need = &wakes};
    memset(&state, 0, sizeof state);
    memset(totals, 0, sizeof totals);
    now_us = start_us;
    starts = 0;
    blobs = 0;
    table_bytes = 0;
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK && limits_bench_restart();
}

const limits_book *limits_bench_book(void) {
    return &state.book;
}

int64_t limits_bench_now(void) {
    return now_us;
}

void limits_bench_pass(int64_t seconds) {
    now_us += seconds * BENCH_SECOND_US;
}

void limits_bench_lose_time(void) {
    now_us = INT64_MIN;
}

bool limits_bench_restart(void) {
    starts++;
    return evtest_kit_start(&kit, starts, now_us) == EVTEST_OK;
}

bool limits_bench_folds_again(void) {
    static limits_state before;
    before = state;
    return evtest_kit_refold(&kit) == EVTEST_OK && memcmp(&before, &state, sizeof before) == 0;
}

static bool step(uint16_t kind, const void *payload, uint32_t bytes) {
    evtest_event event = {.kind = kind, .len = bytes, .payload = payload, .time_us = now_us};
    ev_head head;
    const unsigned char *place;
    if (evtest_kit_step(&kit, &event) != EVTEST_OK) return false;
    for (uint32_t index = 0; evtest_output(&kit.bench, index, &head, &place); index++) {
        totals[head.kind % KINDS]++;
    }
    return true;
}

static bool fold(uint16_t kind, const void *payload, uint32_t bytes) {
    evtest_event event = {.kind = kind, .len = bytes, .payload = payload, .time_us = now_us};
    return evtest_kit_fold(&kit, &event) == EVTEST_OK;
}

bool limits_bench_add(uint64_t account, uint64_t person, uint8_t vendor) {
    unsigned char record[sizeof(crew_account_added) + 1];
    crew_account_added added = {.account = account, .person = person, .goal_milli = CREW_WHOLE_MILLI, .runs_at_once = 1,
                                .name_bytes = 1, .vendor = vendor, .basis = CREW_BY_PLAN};
    memcpy(record, &added, sizeof added);
    record[sizeof added] = 'n';
    return fold(CREW_KIND_ACCOUNT_ADDED, record, sizeof record);
}

bool limits_bench_change(uint64_t account, uint8_t what, uint32_t value, int64_t until_us) {
    crew_account_changed changed = {.account = account, .person = BENCH_PERSON, .until_us = until_us, .value = value,
                                    .what = what};
    return fold(CREW_KIND_ACCOUNT_CHANGED, &changed, sizeof changed);
}

uint8_t limits_bench_hold(const crew_asked *asked) {
    crew_asked whole = *asked;
    crew_answered answered = {0};
    whole.what = CREW_ASK_RESET_HELD;
    if (whole.caller == 0) whole.caller = CREW_CALLER_PERSON;
    if (!step(CREW_KIND_ASKED, &whole, sizeof whole)) return 0;
    return limits_bench_output(CREW_KIND_ANSWERED, 0, &answered, sizeof answered) ? answered.result : 0;
}

bool limits_bench_refuse(uint64_t account, int64_t resets_us) {
    crew_seat_ended ended = {.run = 7, .asked = 6, .account = account, .resets_us = resets_us,
                             .verdict = CREW_ENDED_LIMIT, .item_end = CREW_ITEM_LIMIT, .worst_origin = 1};
    return step(CREW_KIND_SEAT_ENDED, &ended, sizeof ended);
}

static void put_number(core_buf_t *buffer, bool is_known, uint64_t value) {
    core_buf_put_char(buffer, '\t');
    if (is_known) core_buf_put_u64(buffer, value);
}

static void put_end(core_buf_t *buffer, const bench_line *line) {
    put_number(buffer, false, 0);
    put_number(buffer, false, 0);
    core_buf_put_char(buffer, '\t');
    core_buf_put_str(buffer, core_str_from_cstr(line->state));
    put_number(buffer, true, (uint64_t)now_us / MILLIS - (uint64_t)line->age_s * MILLIS);
    core_buf_put_char(buffer, '\n');
}

void limits_bench_line(const bench_line *line) {
    char text[256];
    core_buf_t buffer;
    if (!core_buf_init(&buffer, text, sizeof text)) return;
    core_buf_put_u64(&buffer, line->account);
    core_buf_put_char(&buffer, '\t');
    core_buf_put_str(&buffer, core_str_from_cstr(line->window));
    put_number(&buffer, !line->has_no_share, line->used_ppm);
    put_number(&buffer, line->reset_us != 0, (uint64_t)line->reset_us / MILLIS);
    put_number(&buffer, line->reset_us != 0, 1);
    put_number(&buffer, !line->has_no_pace, line->pace_ppm);
    put_end(&buffer, line);
    limits_bench_text(text, core_buf_len(&buffer));
    table_lines++;
}

void limits_bench_text(const char *text, size_t length) {
    if (length > sizeof table - table_bytes) return;
    memcpy(table + table_bytes, text, length);
    table_bytes += length;
}

const char *limits_bench_table(size_t *length) {
    *length = table_bytes;
    return table;
}

bool limits_bench_tick(void) {
    clock_tick tick = {.at_s = 50, .asked_s = 50};
    return step(CREW_KIND_CLOCK_TICK, &tick, sizeof tick);
}

bool limits_bench_ask(void) {
    uint32_t seconds = limits_need(&state.book, now_us).seconds;
    if (state.book.run.number != 0) limits_bench_pass(seconds);
    table_bytes = 0;
    table_lines = 0;
    return limits_bench_tick() && limits_bench_count(CREW_KIND_PROC_START_WANTED) == 1;
}

bool limits_bench_store(uint64_t run, uint8_t stream) {
    proc_output_stored stored = {.run_id = run, .length = testfit_u32(table_bytes), .stream = stream};
    blobs++;
    hash_of(blobs, stored.hash);
    return step(CREW_KIND_PROC_OUTPUT_STORED, &stored, sizeof stored);
}

void limits_bench_end(uint32_t lines) {
    char text[16];
    core_buf_t buffer;
    if (!core_buf_init(&buffer, text, sizeof text)) return;
    core_buf_put_str(&buffer, core_str_from_cstr("end"));
    put_number(&buffer, true, lines);
    core_buf_put_char(&buffer, '\n');
    limits_bench_text(text, core_buf_len(&buffer));
}

bool limits_bench_read(void) {
    limits_bench_end(table_lines);
    return limits_bench_store(state.book.run.number, PROC_STREAM_STDOUT);
}

bool limits_bench_see(const bench_line *line) {
    if (!limits_bench_ask()) return false;
    limits_bench_line(line);
    return limits_bench_read();
}

bool limits_bench_output(uint16_t kind, uint32_t which, void *payload, uint32_t bytes) {
    uint32_t found = 0;
    const unsigned char *place = NULL;
    ev_head head;
    for (uint32_t index = 0; evtest_output(&kit.bench, index, &head, &place); index++) {
        if (head.kind != kind) continue;
        if (found == which) {
            if (payload != NULL && head.len >= bytes) memcpy(payload, place, bytes);
            return payload == NULL || head.len >= bytes;
        }
        found++;
    }
    return false;
}

uint32_t limits_bench_count(uint16_t kind) {
    uint32_t found = 0;
    while (limits_bench_output(kind, found, NULL, 0)) found++;
    return found;
}

uint32_t limits_bench_outputs(void) {
    return evtest_output_count(&kit.bench);
}

uint32_t limits_bench_total(uint16_t kind) {
    return totals[kind % KINDS];
}

const limits_row *limits_bench_row(uint64_t account, uint8_t window, uint8_t group) {
    const limits_account *found = limits_find(&state.book, account);
    return found == NULL ? NULL : limits_row_of(found, window, group);
}

uint8_t limits_bench_pace(uint64_t account, uint8_t window, uint8_t group) {
    return limits_pace(limits_find(&state.book, account), limits_bench_row(account, window, group), now_us);
}
