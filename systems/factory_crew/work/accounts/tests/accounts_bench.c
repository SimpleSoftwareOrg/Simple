#include "systems/factory_crew/work/accounts/tests/accounts_bench.h"

#include <stddef.h>
#include <string.h>

#include "lib/sim/testfit/testfit.h"

enum { AREA_BYTES = 65536, JOURNAL_BYTES = 1048576, STEP_BYTES = 32768, FIRST_LOGIN = 900 };

static const int64_t start_us = INT64_C(1700000000000000);
static const accounts_state initial = {.book = {.factory_owners = {BENCH_OWNER, BENCH_SECOND_OWNER}}};

static evtest_kit kit;
static accounts_state state;
static int64_t now_us;
static uint64_t logins;
static uint64_t starts;
static _Alignas(8) unsigned char area[AREA_BYTES];
static _Alignas(8) unsigned char scratch[ACCOUNTS_BOOK_BYTES];
static _Alignas(8) unsigned char journal[JOURNAL_BYTES];

static const ev_instance instances[] = {
    {.module = &accounts_module, .state = &state, .initial = &initial, .state_bytes = sizeof state},
};
static const ev_subsystem subsystem = {
    .name = "work", .catalog = &crew_work_catalog, .instances = instances, .instance_count = 1};
static const ev_kind_ref inputs[] = {
    {CREW_KIND_ASKED, &crew_asked_entry},
    {CREW_KIND_SEAT_ASKED, &crew_seat_asked_entry},
    {CREW_KIND_CLOCK_TICK, &clock_tick_entry},
};

static evtest_need need_now(const evtest *bench, void *context, bool time_known) {
    clockwake_need need = accounts_need(&state.book, now_us);
    (void)bench;
    (void)context;
    (void)time_known;
    return (evtest_need){.seconds = need.seconds, .data_time = need.data_time};
}

static const evtest_need_config wakes = {
    .need = need_now, .wake_selector = "work.accounts", .wake_offset = offsetof(accounts_book, wake_s),
    .tick_kind = CREW_KIND_CLOCK_TICK, .wake_kind = CREW_KIND_CLOCK_WAKE};

bool accounts_bench_open(void) {
    evtest_config config = {.system_name = "crew", .subsystem = &subsystem, .module = "work.accounts", .area = area,
                            .area_bytes = sizeof area, .scratch = scratch, .scratch_bytes = sizeof scratch,
                            .system_number = 1};
    evtest_kit_config extra = {.journal = journal, .journal_bytes = sizeof journal, .step_bytes = STEP_BYTES,
                               .inputs = inputs, .input_count = sizeof inputs / sizeof inputs[0], .need = &wakes};
    state = initial;
    now_us = start_us;
    logins = FIRST_LOGIN;
    starts = 0;
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK && accounts_bench_restart();
}

const accounts_book *accounts_bench_book(void) {
    return &state.book;
}

int64_t accounts_bench_now(void) {
    return now_us;
}

void accounts_bench_pass(uint32_t seconds) {
    now_us += (int64_t)seconds * BENCH_SECOND_US;
}

void accounts_bench_lose_time(void) {
    now_us = INT64_MIN;
}

void accounts_bench_find_time(int64_t time_us) {
    now_us = time_us;
}

static bool step(uint16_t kind, const void *payload, uint32_t bytes) {
    evtest_event event = {.kind = kind, .len = bytes, .payload = payload, .time_us = now_us};
    return evtest_kit_step(&kit, &event) == EVTEST_OK;
}

bool accounts_bench_restart(void) {
    starts++;
    return evtest_kit_start(&kit, starts, now_us) == EVTEST_OK;
}

uint64_t accounts_bench_next_number(void) {
    return evtest_next_seq(&kit.bench);
}

uint8_t accounts_bench_ask(const crew_asked *asked, const char *text) {
    static _Alignas(8) unsigned char record[sizeof(crew_asked) + CREW_TEXT_MOST];
    crew_asked fixed = *asked;
    uint64_t number = accounts_bench_next_number();
    crew_answered answered;
    fixed.text_bytes = testfit_u16(strlen(text));
    if (fixed.caller == 0) fixed.caller = CREW_CALLER_PERSON;
    memcpy(record, &fixed, sizeof fixed);
    memcpy(record + sizeof fixed, text, fixed.text_bytes);
    if (!step(CREW_KIND_ASKED, record, testfit_u32(sizeof fixed + fixed.text_bytes))) return 0;
    if (accounts_bench_count(CREW_KIND_ANSWERED) != 1) return 0;
    if (!accounts_bench_output(CREW_KIND_ANSWERED, 0, &answered, sizeof answered)) return 0;
    if (answered.asked != number) return 0;
    if (answered.made != 0 && answered.made != number) return 0;
    return answered.result;
}

uint8_t accounts_bench_say(uint8_t what, uint64_t person, uint64_t account, uint64_t value) {
    crew_asked asked = {.what = what, .person = person, .about = account, .value = value};
    return accounts_bench_ask(&asked, "");
}

uint8_t accounts_bench_lend(uint64_t account, uint64_t person, uint64_t goal, int64_t until_us) {
    const accounts_row *row = accounts_find(&state.book, account);
    crew_asked asked = {.what = CREW_ASK_LEND, .about = account, .second = person, .value = goal, .until_us = until_us};
    if (row == NULL) return 0;
    asked.person = row->person;
    return accounts_bench_ask(&asked, "");
}

uint8_t accounts_bench_bind(uint64_t person, uint64_t account, uint64_t goal) {
    crew_asked asked = {.what = CREW_ASK_BIND, .person = person, .about = account, .second = goal};
    if (goal == 0) asked.what = CREW_ASK_BIND_NEXT;
    return accounts_bench_ask(&asked, "");
}

uint64_t accounts_bench_add(uint64_t person, uint8_t vendor) {
    uint64_t number = accounts_bench_next_number();
    crew_asked asked = {.what = CREW_ASK_ACCOUNT, .person = person, .about = logins, .second = 1,
                        .value = vendor | (uint64_t)CREW_BY_PLAN << 8u};
    logins++;
    return accounts_bench_ask(&asked, "main") == CREW_DONE ? number : 0;
}

uint8_t accounts_bench_rule(const bench_rule *rule) {
    crew_asked asked = {.what = CREW_ASK_VENDOR_RULE, .person = BENCH_OWNER, .about = 5};
    asked.value = rule->vendor | (uint64_t)CREW_YES << 8u | (uint64_t)rule->login_on_server << 16u |
                  (uint64_t)rule->account_change << 24u | (uint64_t)CREW_NO << 32u;
    return accounts_bench_ask(&asked, "a7A7a7a7a7a7a7a7a7a7a7a7a7a7a7a7a7a7a7a7a7a7a7a7a7a7a7a7a7a7a7a7");
}

bool accounts_bench_seat(const crew_seat_asked *seat) {
    return step(CREW_KIND_SEAT_ASKED, seat, sizeof *seat);
}

bool accounts_bench_goal(uint64_t person, uint64_t goal) {
    crew_seat_asked seat = {.step = {.seq = 1, .cluster = 1, .epoch = 1}, .item = goal, .goal = goal, .person = person,
                            .job = CREW_JOB_CODER, .work_class = CREW_PLAIN, .level = CREW_USUAL,
                            .worst_origin = CREW_FROM_OWNER};
    return accounts_bench_seat(&seat);
}

bool accounts_bench_tick(void) {
    clock_tick tick = {.at_s = 50, .asked_s = 50};
    return step(CREW_KIND_CLOCK_TICK, &tick, sizeof tick);
}

bool accounts_bench_output(uint16_t kind, uint32_t which, void *payload, uint32_t bytes) {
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

uint32_t accounts_bench_count(uint16_t kind) {
    uint32_t found = 0;
    while (accounts_bench_output(kind, found, NULL, 0)) found++;
    return found;
}

uint32_t accounts_bench_outputs(void) {
    return evtest_output_count(&kit.bench);
}

uint64_t accounts_bench_bound(uint64_t person, uint64_t goal, uint8_t vendor) {
    accounts_wish wish = {.goal = goal, .person = person, .vendor = vendor};
    const accounts_binding *bound = accounts_bound(&state.book, &wish);
    return bound == NULL ? 0 : bound->account;
}

bool accounts_bench_may_use(uint64_t account, uint64_t person, uint64_t goal) {
    accounts_use use = {.account = account, .person = person, .goal = goal, .now_us = now_us};
    return accounts_may_use(&state.book, &use);
}

bool accounts_bench_folds_again(void) {
    static accounts_state before;
    before = state;
    return evtest_kit_refold(&kit) == EVTEST_OK && memcmp(&before, &state, sizeof before) == 0;
}
