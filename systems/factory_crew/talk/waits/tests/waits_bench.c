#include "systems/factory_crew/talk/waits/tests/waits_bench.h"

#include <string.h>

#include "lib/sim/testfit/testfit.h"

enum { AREA_BYTES = 262144, JOURNAL_BYTES = 8388608, STEP_BYTES = 65536, KINDS = 32, ANSWER_TEXT_MOST = 48 };

static const int64_t start_us = INT64_C(1700000000000000);

static evtest_kit kit;
static waits_state state;
static int64_t now_us;
static uint64_t starts;
static uint32_t totals[KINDS];
static _Alignas(8) unsigned char area[AREA_BYTES];
static _Alignas(8) unsigned char scratch[WAITS_BOOK_BYTES];
static _Alignas(8) unsigned char journal[JOURNAL_BYTES];

static const ev_instance instances[] = {{.module = &waits_module, .state = &state, .state_bytes = sizeof state}};
static const ev_subsystem subsystem = {
    .name = "talk", .catalog = &crew_talk_catalog, .instances = instances, .instance_count = 1};
static const ev_kind_ref inputs[] = {
    {CREW_KIND_WAIT_ASKED, &crew_wait_asked_entry},
    {CREW_KIND_TALK_SAID, &crew_talk_said_entry},
    {CREW_KIND_TALK_GIVEN, &crew_talk_given_entry},
    {CREW_KIND_TALK_ANSWERED, &crew_talk_answered_entry},
    {CREW_KIND_TALK_CLOCK_TICK, &clock_tick_entry},
};

static evtest_need need_now(const evtest *bench, void *context, bool time_known) {
    clockwake_need need = waits_need(&state.book, time_known ? now_us : INT64_MIN);
    (void)bench;
    (void)context;
    return (evtest_need){.seconds = need.seconds, .data_time = need.data_time};
}

static const evtest_need_config wakes = {
    .need = need_now,
    .wake_selector = "talk.waits",
    .wake_offset = offsetof(waits_book, wake_s),
    .tick_kind = CREW_KIND_TALK_CLOCK_TICK,
    .wake_kind = CREW_KIND_TALK_CLOCK_WAKE,
};

bool waits_bench_open(void) {
    evtest_config config = {.system_name = "crew", .subsystem = &subsystem, .module = "talk.waits", .area = area,
                            .area_bytes = sizeof area, .scratch = scratch, .scratch_bytes = sizeof scratch,
                            .system_number = 1};
    evtest_kit_config extra = {.journal = journal, .journal_bytes = sizeof journal, .step_bytes = STEP_BYTES,
                               .inputs = inputs, .input_count = sizeof inputs / sizeof inputs[0], .need = &wakes};
    memset(&state, 0, sizeof state);
    memset(totals, 0, sizeof totals);
    now_us = start_us;
    starts = 0;
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK && waits_bench_restart();
}

const waits_book *waits_bench_book(void) {
    return &state.book;
}

int64_t waits_bench_now(void) {
    return now_us;
}

void waits_bench_set_time(int64_t time_us) {
    now_us = time_us;
}

void waits_bench_pass(int64_t seconds) {
    if (now_us == INT64_MIN) return;
    now_us += seconds * WAITS_BENCH_SECOND_US;
}

void waits_bench_lose_time(void) {
    now_us = INT64_MIN;
}

bool waits_bench_restart(void) {
    starts++;
    return evtest_kit_start(&kit, starts, now_us) == EVTEST_OK;
}

bool waits_bench_folds_again(void) {
    static waits_state before;
    before = state;
    return evtest_kit_refold(&kit) == EVTEST_OK && memcmp(&before, &state, sizeof before) == 0;
}

static bool run_step(uint16_t kind, const void *payload, uint32_t bytes) {
    evtest_event event = {.kind = kind, .len = bytes, .payload = payload, .time_us = now_us};
    ev_head head;
    const unsigned char *place;
    if (evtest_kit_step(&kit, &event) != EVTEST_OK) return false;
    for (uint32_t index = 0; evtest_output(&kit.bench, index, &head, &place); index++) {
        totals[head.kind % KINDS]++;
    }
    return true;
}

bool waits_bench_ask(const crew_wait_asked *asked) {
    return run_step(CREW_KIND_WAIT_ASKED, asked, sizeof *asked);
}

bool waits_bench_say_raw(const crew_talk_said *said, uint64_t *seq_out) {
    unsigned char record[sizeof(crew_talk_said) + 1];
    uint64_t seq = evtest_next_seq(&kit.bench);
    memcpy(record, said, sizeof *said);
    record[sizeof *said] = 'x';
    if (seq_out != NULL) *seq_out = seq;
    return run_step(CREW_KIND_TALK_SAID, record, sizeof record);
}

bool waits_bench_say(uint64_t from_run, uint64_t about, uint64_t *seq_out) {
    crew_talk_said said = {.from_run = from_run, .about = about, .text_bytes = 1, .kind = CREW_TALK_FINDING};
    return waits_bench_say_raw(&said, seq_out);
}

bool waits_bench_give_seq(uint64_t said, uint64_t run, uint64_t *seq_out) {
    crew_talk_given given = {.said = said, .run = run, .how = CREW_TALK_WITH_ANSWER};
    uint64_t seq = evtest_next_seq(&kit.bench);
    if (seq_out != NULL) *seq_out = seq;
    return run_step(CREW_KIND_TALK_GIVEN, &given, sizeof given);
}

bool waits_bench_give(uint64_t said, uint64_t run) {
    return waits_bench_give_seq(said, run, NULL);
}

static uint32_t write_answer(unsigned char *record, const crew_talk_answered *answered) {
    uint32_t text_bytes = answered->text_bytes > ANSWER_TEXT_MOST ? ANSWER_TEXT_MOST : answered->text_bytes;
    memcpy(record, answered, sizeof *answered);
    memset(record + sizeof *answered, 'y', text_bytes);
    return sizeof *answered + text_bytes;
}

bool waits_bench_answer_raw(const crew_talk_answered *answered, uint64_t *seq_out) {
    unsigned char record[sizeof(crew_talk_answered) + ANSWER_TEXT_MOST];
    uint32_t bytes = write_answer(record, answered);
    if (seq_out != NULL) *seq_out = evtest_next_seq(&kit.bench);
    return run_step(CREW_KIND_TALK_ANSWERED, record, bytes);
}

bool waits_bench_answer(uint64_t said, uint64_t *seq_out) {
    crew_talk_answered answered = {.said = said, .author = 1, .text_bytes = 1, .by_whom = CREW_TALK_BY_PERSON};
    return waits_bench_answer_raw(&answered, seq_out);
}

bool waits_bench_tick(uint32_t missed) {
    uint64_t seconds = now_us == INT64_MIN ? 0 : (uint64_t)now_us / (uint64_t)WAITS_BENCH_SECOND_US;
    return waits_bench_tick_at(testfit_low_u32((int64_t)seconds), missed);
}

bool waits_bench_tick_at(uint32_t at_s, uint32_t missed) {
    clock_tick tick = {.missed = missed, .at_s = at_s, .asked_s = at_s};
    return run_step(CREW_KIND_TALK_CLOCK_TICK, &tick, sizeof tick);
}

bool waits_bench_fold_over(const crew_wait_over *over) {
    evtest_event event = {.kind = CREW_KIND_WAIT_OVER, .len = sizeof *over, .payload = over, .time_us = now_us};
    return evtest_kit_fold(&kit, &event) == EVTEST_OK;
}

bool waits_bench_fold_asked(const crew_wait_asked *asked) {
    evtest_event event = {.kind = CREW_KIND_WAIT_ASKED, .len = sizeof *asked, .payload = asked, .time_us = now_us};
    return evtest_kit_fold(&kit, &event) == EVTEST_OK;
}

bool waits_bench_fold_said(const crew_talk_said *said) {
    unsigned char record[sizeof(crew_talk_said) + 1];
    evtest_event event = {.kind = CREW_KIND_TALK_SAID, .len = sizeof record, .payload = record, .time_us = now_us};
    memcpy(record, said, sizeof *said);
    record[sizeof *said] = 'x';
    return evtest_kit_fold(&kit, &event) == EVTEST_OK;
}

bool waits_bench_fold_answered(const crew_talk_answered *answered) {
    unsigned char record[sizeof(crew_talk_answered) + ANSWER_TEXT_MOST];
    evtest_event event = {.kind = CREW_KIND_TALK_ANSWERED,
                          .len = write_answer(record, answered),
                          .payload = record,
                          .time_us = now_us};
    return evtest_kit_fold(&kit, &event) == EVTEST_OK;
}

uint32_t waits_bench_output_count(void) {
    return evtest_output_count(&kit.bench);
}

bool waits_bench_output(uint16_t kind, uint32_t which, void *payload, uint32_t bytes) {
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

uint32_t waits_bench_count(uint16_t kind) {
    uint32_t found = 0;
    while (waits_bench_output(kind, found, NULL, 0)) found++;
    return found;
}

bool waits_bench_over_at(uint32_t which, crew_wait_over *over) {
    return waits_bench_output(CREW_KIND_WAIT_OVER, which, over, sizeof *over);
}

uint32_t waits_bench_wake_count(void) {
    return evtest_wake_count(&kit.bench);
}

bool waits_bench_wake_at(uint32_t which, evtest_wake_record *wake) {
    return evtest_wake(&kit.bench, which, wake);
}

uint32_t waits_bench_total(uint16_t kind) {
    return totals[kind % KINDS];
}

evtest_need_fault waits_bench_need_fault(void) {
    return evtest_kit_need_fault(&kit);
}
