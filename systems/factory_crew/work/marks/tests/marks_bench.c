#include "systems/factory_crew/work/marks/tests/marks_bench.h"

#include <stddef.h>
#include <string.h>

#include "lib/sim/testfit/testfit.h"

enum { AREA_BYTES = 65536, JOURNAL_BYTES = 2097152, STEP_BYTES = 32768 };

static const int64_t start_us = INT64_C(1700000000000000);
static const marks_state initial = {.book = {.factory_owners = {MARKS_BENCH_OWNER, MARKS_BENCH_SECOND}}};

static evtest_kit kit;
static marks_state state;
static int64_t now_us;
static _Alignas(8) unsigned char area[AREA_BYTES];
static _Alignas(8) unsigned char journal[JOURNAL_BYTES];

static const ev_instance instances[] = {
    {.module = &marks_module, .state = &state, .initial = &initial, .state_bytes = sizeof state},
};
static const ev_subsystem subsystem = {
    .name = "work", .catalog = &crew_work_catalog, .instances = instances, .instance_count = 1};
static const ev_kind_ref inputs[] = {
    {CREW_KIND_ASKED, &crew_asked_entry},
    {CREW_KIND_SEAT_GIVEN, &crew_seat_given_entry},
    {CREW_KIND_SEAT_ENDED, &crew_seat_ended_entry},
    {CREW_KIND_SEAT_COST, &crew_seat_cost_entry},
    {CREW_KIND_WORK_JUDGED, &crew_work_judged_entry},
    {CREW_KIND_EXAM_DONE, &crew_exam_done_entry},
    {CREW_KIND_ROLE_SET, &crew_role_set_entry},
};

bool marks_bench_open(void) {
    evtest_config config = {.system_name = "crew", .subsystem = &subsystem, .module = "work.marks", .area = area,
                            .area_bytes = sizeof area, .system_number = 1};
    evtest_kit_config extra = {.journal = journal, .journal_bytes = sizeof journal, .step_bytes = STEP_BYTES,
                               .inputs = inputs, .input_count = sizeof inputs / sizeof inputs[0]};
    state = initial;
    now_us = start_us;
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

const marks_book *marks_bench_book(void) {
    return &state.book;
}

int64_t marks_bench_now(void) {
    return now_us;
}

void marks_bench_pass_us(int64_t delta_us) {
    now_us += delta_us;
}

void marks_bench_pass_days(uint32_t days) {
    now_us += (int64_t)days * MARKS_BENCH_DAY_US;
}

void marks_bench_lose_time(void) {
    now_us = INT64_MIN;
}

void marks_bench_set_time(int64_t time_us) {
    now_us = time_us;
}

static bool step(uint16_t kind, const void *payload, uint32_t bytes) {
    evtest_event event = {.kind = kind, .len = bytes, .payload = payload, .time_us = now_us};
    return evtest_kit_step(&kit, &event) == EVTEST_OK;
}

uint64_t marks_bench_next_seq(void) {
    return evtest_next_seq(&kit.bench);
}

marks_key marks_bench_key(uint8_t job, uint8_t work_class, const char *model) {
    return (marks_key){.model = model, .model_bytes = testfit_u16(strlen(model)), .job = job, .work_class = work_class};
}

uint64_t marks_bench_pack_role(const marks_bench_role_req *req) {
    return (uint64_t)req->job | (uint64_t)req->work_class << 8u | (uint64_t)req->rung << 16u |
           (uint64_t)req->program << 24u | (uint64_t)req->effort << 32u | (uint64_t)req->vendor << 40u;
}

uint8_t marks_bench_ask_raw(const crew_asked *asked, const unsigned char *text, uint32_t len, uint64_t *made) {
    static _Alignas(8) unsigned char record[sizeof(crew_asked) + CREW_TEXT_MOST];
    uint64_t seq = marks_bench_next_seq();
    crew_answered answered = {0};
    if (len > CREW_TEXT_MOST) return 0;
    memcpy(record, asked, sizeof *asked);
    if (len > 0) memcpy(record + sizeof *asked, text, len);
    if (!step(CREW_KIND_ASKED, record, testfit_u32(sizeof *asked + len))) return 0;
    if (marks_bench_count(CREW_KIND_ANSWERED) != 1) return 0;
    if (!marks_bench_output(CREW_KIND_ANSWERED, 0, &answered, sizeof answered)) return 0;
    if (answered.asked != seq) return 0;
    if (made != NULL) *made = answered.made;
    return answered.result;
}

uint8_t marks_bench_ask_exam(uint64_t person, uint8_t caller, const char *row, uint64_t *made) {
    uint32_t len = testfit_u32(strlen(row));
    crew_asked asked = {.person = person, .what = CREW_ASK_EXAM, .caller = caller, .text_bytes = testfit_u16(len)};
    return marks_bench_ask_raw(&asked, (const unsigned char *)row, len, made);
}

uint8_t marks_bench_ask_role(const marks_bench_role_req *req, uint64_t *made) {
    uint32_t len = testfit_u32(strlen(req->model));
    crew_asked asked = {.person = req->person, .about = req->exam, .value = marks_bench_pack_role(req),
                        .what = CREW_ASK_ROLE, .caller = req->caller, .text_bytes = testfit_u16(len)};
    return marks_bench_ask_raw(&asked, (const unsigned char *)req->model, len, made);
}

uint64_t marks_bench_give_seat(uint64_t item, uint8_t job, uint8_t work_class, const char *model) {
    static _Alignas(8) unsigned char record[sizeof(crew_seat_given) + CREW_MODEL_MOST];
    uint64_t seq = marks_bench_next_seq();
    uint32_t len = testfit_u32(strlen(model));
    crew_seat_given given = {.asked = seq, .item = item, .goal = item, .account = 1, .person = MARKS_BENCH_OWNER,
                             .model_bytes = testfit_u16(len), .job = job, .work_class = work_class,
                             .program = CREW_CLAUDE_CODE, .reason = CREW_GIVEN_FIRST};
    if (len > CREW_MODEL_MOST) return 0;
    memcpy(record, &given, sizeof given);
    memcpy(record + sizeof given, model, len);
    return step(CREW_KIND_SEAT_GIVEN, record, testfit_u32(sizeof given + len)) ? seq : 0;
}

bool marks_bench_end_seat(uint64_t run, uint8_t verdict, uint8_t item_end) {
    crew_seat_ended ended = {.run = run, .asked = run, .account = 1, .verdict = verdict, .item_end = item_end,
                             .worst_origin = CREW_FROM_OWNER};
    return step(CREW_KIND_SEAT_ENDED, &ended, sizeof ended);
}

bool marks_bench_cost(const marks_bench_cost_req *req) {
    crew_seat_cost cost = {.run = req->run, .item = req->item, .goal = req->item, .account = 1,
                           .list_price = req->list_price, .share_ppm = req->share_ppm, .known = req->known};
    return step(CREW_KIND_SEAT_COST, &cost, sizeof cost);
}

bool marks_bench_judge(const crew_work_judged *event) {
    return step(CREW_KIND_WORK_JUDGED, event, sizeof *event);
}

bool marks_bench_raw_exam_done(const crew_exam_done *event, const char *model) {
    static _Alignas(8) unsigned char record[sizeof(crew_exam_done) + CREW_MODEL_MOST];
    uint32_t len = testfit_u32(strlen(model));
    if (len > CREW_MODEL_MOST) return false;
    memcpy(record, event, sizeof *event);
    memcpy(record + sizeof *event, model, len);
    return step(CREW_KIND_EXAM_DONE, record, testfit_u32(sizeof *event + len));
}

bool marks_bench_raw_role_set(const crew_role_set *event, const char *model) {
    static _Alignas(8) unsigned char record[sizeof(crew_role_set) + CREW_MODEL_MOST];
    uint32_t len = testfit_u32(strlen(model));
    if (len > CREW_MODEL_MOST) return false;
    memcpy(record, event, sizeof *event);
    memcpy(record + sizeof *event, model, len);
    return step(CREW_KIND_ROLE_SET, record, testfit_u32(sizeof *event + len));
}

bool marks_bench_land_accepted(uint64_t item, uint8_t job, uint8_t work_class, const char *model) {
    uint64_t run = marks_bench_give_seat(item, job, work_class, model);
    crew_work_judged landed = {.run = run, .item = item, .judge = CREW_JUDGE_LANDING, .result = CREW_LANDED};
    return run != 0 && marks_bench_judge(&landed);
}

bool marks_bench_output(uint16_t kind, uint32_t which, void *payload, uint32_t bytes) {
    uint32_t found = 0;
    const unsigned char *place = NULL;
    ev_head head;
    for (uint32_t idx = 0; evtest_output(&kit.bench, idx, &head, &place); idx++) {
        if (head.kind != kind) continue;
        if (found == which) {
            if (payload != NULL && head.len >= bytes) memcpy(payload, place, bytes);
            return payload == NULL || head.len >= bytes;
        }
        found++;
    }
    return false;
}

uint32_t marks_bench_count(uint16_t kind) {
    uint32_t found = 0;
    while (marks_bench_output(kind, found, NULL, 0)) found++;
    return found;
}

uint32_t marks_bench_outputs(void) {
    return evtest_output_count(&kit.bench);
}

bool marks_bench_folds_again(void) {
    static marks_state before;
    before = state;
    return evtest_kit_refold(&kit) == EVTEST_OK && memcmp(&before, &state, sizeof before) == 0;
}
