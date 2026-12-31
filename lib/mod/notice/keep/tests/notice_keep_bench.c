#include "lib/mod/notice/keep/tests/notice_keep_bench.h"
#include "lib/sim/testfit/testfit.h"

#include <string.h>

enum { AREA_BYTES = 524288, JOURNAL_BYTES = 16777216, RECORD_BYTES = 2048, SECOND_MICROS = 1000000 };

static _Alignas(8) unsigned char bench_area[AREA_BYTES];
static _Alignas(8) unsigned char bench_journal[JOURNAL_BYTES];
static _Alignas(8) unsigned char record[RECORD_BYTES];
static _Alignas(16) notice_book bench_scratch;
static keep_state bench_state;
static keep_state bench_initial;
static keep_state bench_copy;
static evtest_kit kit;
static bool replays_each;

static const notice_keep_row bench_rows[] = {
    {KEEP_BENCH_REVIEW, {.first = NOTICERULE_STEP_PERSON, .action = NOTICERULE_ACTION_OPEN, .answer = NOTICERULE_WAY_OWN}},
    {KEEP_BENCH_MACHINE, {.first = NOTICERULE_STEP_LEAD, .action = NOTICERULE_ACTION_LOOK, .may_claim = NOTICERULE_FACT_STANDSTILL,
                          .answer = NOTICERULE_WAY_OWN}},
    {KEEP_BENCH_ACT, {.first = NOTICERULE_STEP_LEAD, .action = NOTICERULE_ACTION_ANSWER, .may_claim = NOTICERULE_FACT_NO_UNDO,
                      .answer = NOTICERULE_WAY_TOUCH}},
    {KEEP_BENCH_NEWS, {.first = NOTICERULE_STEP_PERSON, .action = NOTICERULE_ACTION_NONE, .answer = NOTICERULE_WAY_OWN}},
    {KEEP_BENCH_FULL, {.first = NOTICERULE_STEP_LEAD, .action = NOTICERULE_ACTION_LOOK, .answer = NOTICERULE_WAY_OWN}},
    {KEEP_BENCH_BROKEN, {.action = NOTICERULE_ACTION_LOOK, .answer = NOTICERULE_WAY_OWN}},
};

static const notice_keep_row other_rows[] = {
    {KEEP_BENCH_REVIEW, {.first = NOTICERULE_STEP_OWNERS, .action = NOTICERULE_ACTION_NONE, .answer = NOTICERULE_WAY_OWN}},
};

static const ev_entry *const bench_entries[] = {
    &notice_raise_entry,    &notice_over_entry,   &notice_kept_entry,  &notice_closed_entry,   &notice_refused_entry,
    &notice_answered_entry, &notice_handed_entry, &notice_later_entry, &notice_keep_many_entry};
static const ev_catalog *const bench_libraries[] = {&notice_library};
static const ev_catalog bench_catalog = {.name = "bench.work", .scope = 1, .entries = bench_entries, .entry_count = 9,
                                         .libraries = bench_libraries, .library_count = 1};
static const ev_instance bench_instances[] = {
    {.module = &keep_module, .state = &bench_state, .initial = &bench_initial, .state_bytes = sizeof bench_state},
    {.module = &notice_keep_first_sender},
    {.module = &notice_keep_second_sender},
};
static const ev_subsystem bench_subsystem = {
    .name = "work", .catalog = &bench_catalog, .instances = bench_instances, .instance_count = 3};
static const ev_kind_ref bench_inputs[] = {
    {KEEP_BENCH_RAISE, &notice_raise_entry},   {KEEP_BENCH_OVER, &notice_over_entry},         {KEEP_BENCH_CLOSED, &notice_closed_entry},
    {KEEP_BENCH_ANSWERED, &notice_answered_entry}, {KEEP_BENCH_HANDED, &notice_handed_entry}, {KEEP_BENCH_LATER, &notice_later_entry},
    {KEEP_BENCH_REFUSED, &notice_refused_entry},   {KEEP_BENCH_MANY, &notice_keep_many_entry},
};

bool keep_bench_open(bool replay_each) {
    evtest_config config = {.system_name = "bench", .subsystem = &bench_subsystem, .module = "notice.keep",
                            .area = bench_area, .area_bytes = sizeof bench_area, .scratch = &bench_scratch,
                            .scratch_bytes = sizeof bench_scratch};
    evtest_kit_config extra = {.journal = bench_journal, .journal_bytes = sizeof bench_journal, .step_bytes = AREA_BYTES,
                               .inputs = bench_inputs, .input_count = sizeof bench_inputs / sizeof bench_inputs[0]};
    bench_initial.table = (notice_keep_table){.rows = bench_rows, .count = sizeof bench_rows / sizeof bench_rows[0],
                                              .full_kind = KEEP_BENCH_FULL};
    replays_each = replay_each;
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

evtest_kit *keep_bench_kit(void) {
    return &kit;
}

const keep_state *keep_bench_state(void) {
    return &bench_state;
}

void keep_bench_change_table(void) {
    bench_initial.table = (notice_keep_table){.rows = other_rows, .count = 1};
}

bool keep_bench_replays(void) {
    memcpy(&bench_copy, &bench_state, sizeof bench_copy);
    if (evtest_kit_refold(&kit) != EVTEST_OK) return false;
    return memcmp(&bench_copy.book, &bench_state.book, sizeof bench_copy.book) == 0 &&
           memcmp(&bench_copy.heard, &bench_state.heard, sizeof bench_copy.heard) == 0;
}

int64_t keep_bench_us(uint32_t at_s) {
    return at_s == 0 ? INT64_MIN : (int64_t)at_s * SECOND_MICROS;
}

bool keep_bench_restart(uint32_t at_s) {
    memcpy(&bench_copy, &bench_state, sizeof bench_copy);
    return evtest_kit_start(&kit, 2, keep_bench_us(at_s)) == EVTEST_OK && memcmp(&bench_copy, &bench_state, sizeof bench_copy) == 0;
}

evtest_rc keep_bench_step(uint16_t kind, const void *payload, uint32_t length, int64_t time_us) {
    evtest_event event = {.kind = kind, .len = length, .payload = payload, .time_us = time_us};
    evtest_rc result = evtest_kit_step(&kit, &event);
    if (result == EVTEST_OK && replays_each && !keep_bench_replays()) return EVTEST_INVALID;
    return result;
}

notice_keep_say keep_bench_says(uint16_t kind, uint32_t thing, uint64_t source) {
    notice_keep_say say = {.raise = {.kind = kind, .source = source, .source_system = 1}, .title = "Machine 3 is silent",
                           .words = "Nobody has heard from it.", .choices = ""};
    memcpy(say.raise.subject, &thing, sizeof thing);
    return say;
}

notice_keep_say keep_bench_ends(uint16_t kind, uint32_t thing, uint64_t source) {
    notice_keep_say say = {.over = {.kind = kind, .source = source, .source_system = 1, .how = NOTICE_HOW_OVER}, .ends = true};
    memcpy(say.over.subject, &thing, sizeof thing);
    return say;
}

static notice_keep_say measured(const notice_keep_say *say) {
    notice_keep_say full = *say;
    if (say->ends) return full;
    full.raise.title_bytes = testfit_u16(strlen(say->title));
    full.raise.words_bytes = testfit_u16(strlen(say->words));
    full.raise.choices_bytes = testfit_u16(strlen(say->choices));
    return full;
}

static evtest_rc send_measured(const notice_keep_say *say, uint32_t at_s) {
    notice_keep_say full = measured(say);
    uint32_t length = notice_keep_say_write(&full, record);
    return keep_bench_step(say->ends ? KEEP_BENCH_OVER : KEEP_BENCH_RAISE, record, length, keep_bench_us(at_s));
}

bool keep_bench_send(const notice_keep_say *say, uint32_t at_s) {
    return send_measured(say, at_s) == EVTEST_OK;
}

bool keep_bench_send_broken(const notice_keep_say *say, uint32_t at_s) {
    evtest_rc result;
    notice_keep_breaks = true;
    result = send_measured(say, at_s);
    notice_keep_breaks = false;
    return result == EVTEST_REFUSED && keep_bench_replays();
}

bool keep_bench_answered(uint64_t number, uint32_t at_s) {
    notice_closed closed = {.number = number, .person = 3, .how = NOTICE_HOW_ANSWERED};
    return keep_bench_step(KEEP_BENCH_CLOSED, &closed, sizeof closed, keep_bench_us(at_s)) == EVTEST_OK;
}

void keep_bench_from(uint64_t source_number) {
    evtest_set_source(&kit.bench, source_number);
}

uint64_t keep_bench_next(void) {
    return evtest_next_seq(&kit.bench);
}

bool keep_bench_raise(uint16_t kind, uint32_t thing, uint64_t source, uint32_t at_s) {
    notice_keep_say say = keep_bench_says(kind, thing, source);
    return keep_bench_send(&say, at_s);
}

bool keep_bench_over(uint16_t kind, uint32_t thing, uint64_t source, uint32_t at_s) {
    notice_keep_say say = keep_bench_ends(kind, thing, source);
    return keep_bench_send(&say, at_s);
}

bool keep_bench_many(uint32_t count, uint32_t at_s) {
    notice_keep_many many = {.count = count};
    for (uint32_t index = 0; index < count; index++) notice_keep_sent[index] = measured(&notice_keep_sent[index]);
    return keep_bench_step(KEEP_BENCH_MANY, &many, sizeof many, keep_bench_us(at_s)) == EVTEST_OK;
}

uint32_t keep_bench_count(uint16_t kind) {
    uint32_t found = 0;
    for (uint32_t index = 0; index < evtest_output_count(&kit.bench); index++) {
        ev_head head;
        if (evtest_output(&kit.bench, index, &head, NULL) && head.kind == kind) found++;
    }
    return found;
}

bool keep_bench_silent(void) {
    return evtest_output_count(&kit.bench) == 0;
}

bool keep_bench_heard(uint16_t kind, uint32_t nth, void *event, uint32_t length) {
    uint32_t found = 0;
    memset(event, 0, length);
    for (uint32_t index = 0; index < evtest_output_count(&kit.bench); index++) {
        const unsigned char *payload = NULL;
        ev_head head;
        if (!evtest_output(&kit.bench, index, &head, &payload) || head.kind != kind || head.len < length) continue;
        found++;
        if (found != nth + 1) continue;
        memcpy(event, payload, length);
        return true;
    }
    return false;
}

uint32_t keep_bench_refused(void) {
    notice_refused refused;
    return keep_bench_heard(KEEP_BENCH_REFUSED, 0, &refused, sizeof refused) ? refused.reason : 0u;
}

uint32_t keep_bench_open_rows(void) {
    uint32_t found = 0;
    for (uint32_t place = 0; notice_book_next(&bench_state.book, &place); place++) {
        if (bench_state.book.rows[place].how == 0) found++;
    }
    return found;
}

uint32_t keep_bench_rows(void) {
    uint32_t found = 0;
    for (uint32_t place = 0; notice_book_next(&bench_state.book, &place); place++) found++;
    return found;
}

const notice_row *keep_bench_row(uint16_t kind, uint32_t thing) {
    uint8_t subject[NOTICE_SUBJECT_BYTES] = {0};
    uint32_t place;
    memcpy(subject, &thing, sizeof thing);
    place = notice_book_by_cause(&bench_state.book, kind, subject);
    return place == NOTICE_BOOK_NONE ? NULL : &bench_state.book.rows[place];
}

bool keep_bench_is_open(uint16_t kind, uint32_t thing) {
    const notice_row *row = keep_bench_row(kind, thing);
    return row != NULL && row->how == 0;
}
