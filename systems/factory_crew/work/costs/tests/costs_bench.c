#include "systems/factory_crew/work/costs/tests/costs_bench.h"

#include <stddef.h>
#include <string.h>

enum { AREA_BYTES = 1048576, JOURNAL_BYTES = 8388608, STEP_BYTES = 65536 };

static evtest_kit kit;
static costs_state state;
static int64_t now_us;
static _Alignas(8) unsigned char area[AREA_BYTES];
static _Alignas(8) unsigned char scratch[sizeof(costs_book)];
static _Alignas(8) unsigned char journal[JOURNAL_BYTES];

static const ev_instance instances[] = {{.module = &costs_module, .state = &state, .state_bytes = sizeof state}};
static const ev_subsystem subsystem = {
    .name = "work", .catalog = &crew_work_catalog, .instances = instances, .instance_count = 1};
static const ev_kind_ref inputs[] = {
    {CREW_KIND_ASKED, &crew_asked_entry},
    {CREW_KIND_SEAT_GIVEN, &crew_seat_given_entry},
    {CREW_KIND_SEAT_ENDED, &crew_seat_ended_entry},
    {CREW_KIND_SEAT_COST, &crew_seat_cost_entry},
    {CREW_KIND_LIMIT_SEEN, &crew_limit_seen_entry},
    {CREW_KIND_PURSE_USED, &crew_purse_used_entry},
};

bool costs_bench_open(void) {
    evtest_config config = {.system_name = "crew", .subsystem = &subsystem, .module = "work.costs", .area = area,
                            .area_bytes = sizeof area, .scratch = scratch, .scratch_bytes = sizeof scratch,
                            .system_number = 1};
    evtest_kit_config extra = {.journal = journal, .journal_bytes = sizeof journal, .step_bytes = STEP_BYTES,
                               .inputs = inputs, .input_count = sizeof inputs / sizeof inputs[0]};
    memset(&state, 0, sizeof state);
    now_us = BENCH_START_US;
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

const costs_book *costs_bench_book(void) {
    return &state.book;
}

int64_t costs_bench_now(void) {
    return now_us;
}

void costs_bench_pass(int64_t seconds) {
    now_us += seconds * BENCH_SECOND_US;
}

void costs_bench_set_time(int64_t time_us) {
    now_us = time_us;
}

uint64_t costs_bench_next_seq(void) {
    return evtest_next_seq(&kit.bench);
}

static bool step_event(uint16_t kind, const void *payload, uint32_t bytes) {
    evtest_event event = {.kind = kind, .len = bytes, .payload = payload, .time_us = now_us};
    return evtest_kit_step(&kit, &event) == EVTEST_OK;
}

static bool fold_event(uint16_t kind, const void *payload, uint32_t bytes) {
    evtest_event event = {.kind = kind, .len = bytes, .payload = payload, .time_us = now_us};
    return evtest_kit_fold(&kit, &event) == EVTEST_OK;
}

uint8_t costs_bench_price(uint64_t goal, uint64_t person, uint8_t caller, uint64_t price_ppm) {
    crew_asked asked = {.what = CREW_ASK_PRICE, .caller = caller, .person = person, .about = goal, .value = price_ppm};
    crew_answered answered;
    uint64_t seq = costs_bench_next_seq();
    if (!step_event(CREW_KIND_ASKED, &asked, sizeof asked)) return 0;
    if (costs_bench_count(CREW_KIND_ANSWERED) != 1) return 0;
    if (!costs_bench_output(CREW_KIND_ANSWERED, 0, &answered, sizeof answered)) return 0;
    if (answered.asked != seq) return 0;
    return answered.result;
}

uint64_t costs_bench_bill_ask(uint64_t person, uint64_t purse, uint64_t amount, int64_t until_us) {
    crew_asked asked = {.what = CREW_ASK_BILL, .caller = CREW_CALLER_PERSON, .person = person, .about = purse,
                        .value = amount, .until_us = until_us};
    uint64_t seq = costs_bench_next_seq();
    return fold_event(CREW_KIND_ASKED, &asked, sizeof asked) ? seq : 0;
}

uint64_t costs_bench_given(const bench_given_spec *spec) {
    static _Alignas(8) unsigned char record[sizeof(crew_seat_given) + CREW_MODEL_MOST];
    const char *model = spec->model == NULL ? "m" : spec->model;
    uint32_t model_bytes = strlen(model) & UINT16_MAX;
    crew_seat_given given = {.asked = 1, .item = spec->item, .goal = spec->goal, .account = spec->account,
                             .person = spec->person, .purse = BENCH_PURSE, .model_bytes = model_bytes & UINT16_MAX, .job = spec->job,
                             .work_class = CREW_PLAIN, .program = spec->program == 0 ? CREW_CLAUDE_CODE : spec->program, .reason = CREW_GIVEN_FIRST};
    uint64_t seq = costs_bench_next_seq();
    memcpy(record, &given, sizeof given);
    memcpy(record + sizeof given, model, model_bytes);
    return fold_event(CREW_KIND_SEAT_GIVEN, record, sizeof given + model_bytes) ? seq : 0;
}

bool costs_bench_ended(uint64_t run, uint64_t account, uint64_t tokens) {
    crew_seat_ended ended = {.run = run, .asked = 1, .account = account, .tokens = tokens,
                             .verdict = CREW_ENDED_DONE, .item_end = CREW_ITEM_DONE, .worst_origin = CREW_FROM_OWNER};
    return step_event(CREW_KIND_SEAT_ENDED, &ended, sizeof ended);
}

bool costs_bench_fold_cost(const crew_seat_cost *cost) {
    return fold_event(CREW_KIND_SEAT_COST, cost, sizeof *cost);
}

bool costs_bench_fold_goal_priced(uint64_t goal, uint64_t person, uint32_t price_ppm) {
    crew_goal_priced priced = {.goal = goal, .person = person, .price_ppm = price_ppm};
    return fold_event(CREW_KIND_GOAL_PRICED, &priced, sizeof priced);
}

bool costs_bench_fold_goal_over(uint64_t goal, uint32_t used_ppm, uint32_t price_ppm) {
    crew_goal_over over = {.goal = goal, .used_ppm = used_ppm, .price_ppm = price_ppm};
    return fold_event(CREW_KIND_GOAL_OVER, &over, sizeof over);
}

bool costs_bench_limit(const bench_limit_spec *spec) {
    crew_limit_seen seen = {.account = spec->account, .read_us = now_us, .resets_us = spec->resets_us,
                            .used_ppm = spec->used_ppm, .window = spec->window, .state = CREW_LIMIT_LASTS,
                            .known = spec->known, .source = CREW_FROM_USAGE, .limit_group = spec->group};
    return step_event(CREW_KIND_LIMIT_SEEN, &seen, sizeof seen);
}

bool costs_bench_purse_used(const bench_purse_spec *spec) {
    crew_purse_used used = {.purse = spec->purse, .run = spec->run, .answer = spec->answer, .amount = spec->amount,
                            .basis = spec->basis};
    return step_event(CREW_KIND_PURSE_USED, &used, sizeof used);
}

bool costs_bench_output(uint16_t kind, uint32_t which, void *payload, uint32_t bytes) {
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

uint32_t costs_bench_count(uint16_t kind) {
    uint32_t found = 0;
    while (costs_bench_output(kind, found, NULL, 0)) found++;
    return found;
}

bool costs_bench_folds_again(void) {
    static costs_state before;
    before = state;
    return evtest_kit_refold(&kit) == EVTEST_OK && memcmp(&before, &state, sizeof before) == 0;
}
