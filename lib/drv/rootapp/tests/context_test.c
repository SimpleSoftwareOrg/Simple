#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/rootapp/rootapp.h"

enum {
    TABLE_BYTES = 32768,
    STATE_BYTES = 256,
    COUNT_BYTES = 8,
    MEMORY_BYTES = 1048576,
    PLAN_ROWS = 64,
    SCRATCH_BYTES = 64,
    GROUP_BYTES = 262144,
    BLOCK_BYTES = 4096,
    WINDOW_BYTES = 73728,
    RESERVE_BYTES = 65536,
    TURNS = 16,
    MARK = 7
};

static _Alignas(8) unsigned char tables[TABLE_BYTES];
static _Alignas(8) unsigned char states[STATE_BYTES];
static _Alignas(8) unsigned char memory[MEMORY_BYTES];
static _Alignas(16) unsigned char scratch[SCRATCH_BYTES];
static _Alignas(8) evplan_kind kinds[PLAN_ROWS];
static _Alignas(8) evplan_ref refs[PLAN_ROWS];
static _Alignas(8) evplan_instance instances[PLAN_ROWS];

static const ev_field total = {.name = "total", .scalar = EV_U64, .count = 1};
static const ev_entry added = {.name = "counts.added", .border = EV_INTERNAL, .use = EV_RECORDED_ONLY, .fixed_bytes = COUNT_BYTES,
                               .fields = &total, .field_count = 1};
static const ev_entry *const entries[] = {&added};
static const ev_catalog counts = {.name = "tally.counts", .scope = EV_SCOPE_FIRST_SUBSYSTEM, .entries = entries, .entry_count = 1};
static const ev_module counter = {.name = "counts.counter", .state_bytes = COUNT_BYTES};
static const ev_instance file_instances[] = {{.module = &counter, .state_bytes = COUNT_BYTES}};
static const ev_subsystem file_subsystem = {.name = "counts", .catalog = &counts, .instances = file_instances, .instance_count = 1};
static const ev_system file_system = {.name = "tally", .subsystems = &file_subsystem, .subsystem_count = 1, .step_bytes = 1024};
static const ev_system first_system = {.name = "first", .subsystems = &file_subsystem, .subsystem_count = 1, .step_bytes = 1024};
static const ev_system *const file_systems[] = {&first_system, &file_system};
static const ev_application file_application = {.name = "demo", .systems = file_systems, .system_count = 2};
static const evhost_config file_host = {.application = &file_application, .group_bytes = GROUP_BYTES, .window_bytes = WINDOW_BYTES,
                                        .block_bytes = BLOCK_BYTES, .group_steps = 4, .scratch_bytes = SCRATCH_BYTES,
                                        .refusal_limit = 1, .reserve_bytes = RESERVE_BYTES};
static rootapp application;

static const unsigned char *state_of(const void *context) {
    const ev_system *system = context;
    return system == NULL ? NULL : system->subsystems[0].instances[0].state;
}

static uint32_t fate(const void *context, const unsigned char *hash) {
    const unsigned char *state = state_of(context);
    return state == NULL ? 0 : (uint32_t)state[0] + hash[0];
}

static uint32_t known(const void *context, uint32_t number) {
    const unsigned char *state = state_of(context);
    return state == NULL ? 0 : state[0] + number;
}

static bool writes(const void *context, const keyserve_view *view, core_buf_t *text) {
    return state_of(context) != NULL && view == NULL && text == NULL;
}

static rootapp_state seated(const root_config *config) {
    const evseat_room room = {.states = states, .state_bytes = sizeof states, .tables = tables, .table_bytes = sizeof tables,
                              .plan = {.kinds = kinds, .kind_cap = PLAN_ROWS, .refs = refs, .ref_cap = PLAN_ROWS,
                                       .instances = instances, .instance_cap = PLAN_ROWS},
                              .memory = {.bytes = memory, .size = sizeof memory}, .scratch = scratch,
                              .scratch_bytes = sizeof scratch, .states_are_zero = true};
    const rootapp_export exported = {.contract = ROOTAPP_CONTRACT, .text = {ROOTAPP_TEXT_0, ROOTAPP_TEXT_1, ROOTAPP_TEXT_2, ROOTAPP_TEXT_3},
                                     .shape = ROOTAPP_SHAPE, .config = config};
    const rootapp_host host = {.room = &room};
    rootapp_state state;
    memset(states, 0, sizeof states);
    memset(tables, 0, sizeof tables);
    state = rootapp_begin(&application, &exported, &host);
    for (uint32_t turn = 0; state == ROOTAPP_GOING && turn < TURNS; turn++) state = rootapp_turn(&application);
    return state;
}

static const char *seated_words(const root_config *config) {
    return seated(config) == ROOTAPP_READY ? "ready" : application.sentence;
}

static size_t state_place(uint16_t system) {
    const unsigned char *state = application.seat.systems[system].subsystems[0].instances[0].state;
    size_t place = 0;
    while (place < sizeof states && states + place != state) place++;
    return place;
}

static pageline_state line_state(const void *context, const root_line_ask *ask) {
    return state_of(context) != NULL && ask == NULL ? PAGELINE_PAGE_SAME : PAGELINE_PAGE_GONE;
}

static void t_a_page_reads_the_state_in_the_memory_of_the_program(ctest_t *test) {
    static const unsigned char hash[] = {1};
    static const root_key_page keys = {.asks = {.context = &file_system, .known = known}, .screen = {.context = &file_system, .write = writes}};
    static const root_line line = {.context = &file_system, .state = line_state};
    static const root_config config = {.host = &file_host, .key_page = &keys, .line = &line, .media_fate = {.context = &file_system, .look = fate}};
    const root_config *taken = &application.config;
    CHECK_EQ_STR(test, seated_words(&config), "ready");
    CHECK_EQ_U64(test, fate(&file_system, hash), 0);
    states[state_place(1)] = MARK;
    CHECK_EQ_U64(test, taken->media_fate.look(taken->media_fate.context, hash), MARK + 1u);
    CHECK_EQ_U64(test, taken->key_page->asks.known(taken->key_page->asks.context, 2), MARK + 2u);
    CHECK(test, state_place(0) != state_place(1) && state_place(1) < sizeof states);
    CHECK(test, taken->key_page->screen.write(taken->key_page->screen.context, NULL, NULL));
    CHECK_EQ_I64(test, taken->line->state(taken->line->context, NULL), PAGELINE_PAGE_SAME);
}

static void t_a_context_that_nobody_gave_stays_away(ctest_t *test) {
    static const root_key_page keys = {.asks = {.known = known}};
    static const root_config config = {.host = &file_host, .key_page = &keys};
    CHECK_EQ_STR(test, seated_words(&config), "ready");
    CHECK(test, application.config.media_fate.context == NULL && application.config.exports.context == NULL);
    CHECK(test, application.config.key_page->asks.context == NULL && application.config.key_page->asks.known == known);
}

static void t_a_context_that_is_none_of_the_systems_is_refused(ctest_t *test) {
    static const char SENTENCE[] = "the application names a state that is none of its systems";
    static const root_key_page asks = {.asks = {.context = states}};
    static const root_key_page screen = {.asks = {.context = &file_system}, .screen = {.context = states}};
    static const root_line bad_line = {.context = states};
    static const root_config wrong[] = {{.host = &file_host, .key_page = &asks},
                                 {.host = &file_host, .key_page = &screen},
                                 {.host = &file_host, .line = &bad_line},
                                 {.host = &file_host, .check_context = states},
                                 {.host = &file_host, .media_fate = {.context = states}},
                                 {.host = &file_host, .exports = {.context = states}}};
    for (size_t index = 0; index < sizeof wrong / sizeof wrong[0]; index++) {
        CHECK_EQ_I64(test, seated(&wrong[index]), ROOTAPP_REFUSED);
        CHECK_EQ_STR(test, application.sentence, SENTENCE);
        CHECK_EQ_I64(test, rootapp_turn(&application), ROOTAPP_REFUSED);
    }
}

CTEST_SUITE("context",
            {"a_page_reads_the_state_in_the_memory_of_the_program", t_a_page_reads_the_state_in_the_memory_of_the_program},
            {"a_context_that_nobody_gave_stays_away", t_a_context_that_nobody_gave_stays_away},
            {"a_context_that_is_none_of_the_systems_is_refused", t_a_context_that_is_none_of_the_systems_is_refused})
