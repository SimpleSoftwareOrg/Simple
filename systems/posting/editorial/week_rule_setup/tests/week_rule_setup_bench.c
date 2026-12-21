#include <string.h>

#include "systems/posting/editorial/week_rule_setup/tests/week_rule_setup_bench.h"
#include "lib/mod/call/catalog/call_catalog.h"

static _Alignas(16) unsigned char week_rule_setup_bench_area[131072];
static _Alignas(16) unsigned char week_rule_setup_bench_journal[262144];
static _Alignas(16) unsigned char week_rule_setup_bench_scratch[32768];
static _Alignas(16) unsigned char week_rule_setup_bench_payload[CALL_REQUEST_BYTES + 4096];
static posting_setup_state week_rule_setup_bench_owners_state;
static rules_state week_rule_setup_bench_rules_state;
static evtest_kit week_rule_setup_bench_kit;

static const ev_selector week_rule_setup_bench_owner_sel[] = {
    {.name = "editorial.setup_owners", .bytes = sizeof(posting_setup_state)}};
static const ev_selector week_rule_setup_bench_rules_sel[] = {
    {.name = "editorial.rules", .bytes = sizeof(rules_state)}};

static const ev_module week_rule_setup_bench_owner_stub = {
    .name = "editorial.owner_stub", .selectors = week_rule_setup_bench_owner_sel, .selector_count = 1,
    .state_bytes = sizeof(posting_setup_state)};
static const ev_module week_rule_setup_bench_rules_stub = {
    .name = "editorial.rules_stub", .selectors = week_rule_setup_bench_rules_sel, .selector_count = 1,
    .state_bytes = sizeof(rules_state)};

static const ev_instance week_rule_setup_bench_instances[] = {
    {.module = &week_rule_setup_module},
    {.module = &week_rule_setup_bench_owner_stub, .state = &week_rule_setup_bench_owners_state,
     .state_bytes = sizeof week_rule_setup_bench_owners_state},
    {.module = &week_rule_setup_bench_rules_stub, .state = &week_rule_setup_bench_rules_state,
     .state_bytes = sizeof week_rule_setup_bench_rules_state},
};

static const ev_subsystem week_rule_setup_bench_subsystem = {
    .name = "editorial",
    .catalog = &editorial_catalog,
    .instances = week_rule_setup_bench_instances,
    .instance_count = sizeof week_rule_setup_bench_instances / sizeof week_rule_setup_bench_instances[0],
};

static const ev_kind_ref week_rule_setup_bench_inputs[] = {
    {EDITORIAL_CALL_ASKED, &call_asked_entry},
};

static uint8_t week_rule_setup_bench_u8(size_t value) {
    uint8_t out = 0u;
    if (value > UINT8_MAX) return 0u;
    memcpy(&out, &value, sizeof out);
    return out;
}

static uint32_t week_rule_setup_bench_u32(size_t value) {
    uint32_t out = 0u;
    if (value > UINT32_MAX) return 0u;
    memcpy(&out, &value, sizeof out);
    return out;
}

void week_rule_setup_bench_reset(void) {
    memset(&week_rule_setup_bench_owners_state, 0, sizeof week_rule_setup_bench_owners_state);
    rules_state_init(&week_rule_setup_bench_rules_state);
    memset(week_rule_setup_bench_area, 0, sizeof week_rule_setup_bench_area);
    memset(week_rule_setup_bench_journal, 0, sizeof week_rule_setup_bench_journal);
    memset(week_rule_setup_bench_scratch, 0, sizeof week_rule_setup_bench_scratch);
    memset(&week_rule_setup_bench_kit, 0, sizeof week_rule_setup_bench_kit);
}

bool week_rule_setup_bench_open(void) {
    evtest_config config = {.system_name = "posting", .subsystem = &week_rule_setup_bench_subsystem,
                            .module = "editorial.week_rule_setup", .area = week_rule_setup_bench_area,
                            .area_bytes = sizeof week_rule_setup_bench_area,
                            .scratch = week_rule_setup_bench_scratch,
                            .scratch_bytes = sizeof week_rule_setup_bench_scratch, .system_number = 7u};
    evtest_kit_config extra = {.journal = week_rule_setup_bench_journal,
                               .journal_bytes = sizeof week_rule_setup_bench_journal,
                               .step_bytes = WEEK_RULE_SETUP_BENCH_STEP,
                               .inputs = week_rule_setup_bench_inputs,
                               .input_count = 1u};
    week_rule_setup_bench_reset();
    return evtest_kit_open(&week_rule_setup_bench_kit, &config, &extra, NULL) == EVTEST_OK;
}

posting_setup_state *week_rule_setup_bench_owners(void) { return &week_rule_setup_bench_owners_state; }
rules_state *week_rule_setup_bench_rules(void) { return &week_rule_setup_bench_rules_state; }

void week_rule_setup_bench_seed_owner(const char *email) {
    size_t len = email != NULL ? strlen(email) : 0u;
    posting_setup_person *person = &week_rule_setup_bench_owners_state.people[0];
    if (len > POSTING_SETUP_EMAIL_MAX) len = POSTING_SETUP_EMAIL_MAX;
    person->number = 1u;
    person->active = 1u;
    person->email_bytes = week_rule_setup_bench_u8(len);
    memcpy(person->email, email, len);
    week_rule_setup_bench_owners_state.owner_count = 1u;
    week_rule_setup_bench_owners_state.owner_bytes[0] = week_rule_setup_bench_u8(len);
    memcpy(week_rule_setup_bench_owners_state.owner_emails, email, len);
    week_rule_setup_bench_owners_state.owners_held = 1u;
}

static void week_rule_setup_bench_request(call_request *request, uint8_t caller, uint32_t person,
                                           uint16_t tool) {
    memset(request, 0, sizeof *request);
    request->ticket.conn = 9u;
    request->ticket.person = person;
    request->ticket.tool = tool;
    request->ticket.caller = caller;
    request->starts = 1u;
    request->address.system = 7u;
    request->address.slot = 1u;
}

evtest_rc week_rule_setup_bench_submit(const char *args, uint8_t caller, uint32_t person, uint16_t tool) {
    call_request request;
    size_t len = args != NULL ? strlen(args) : 0u;
    evtest_event event;
    if (len > 4096u) return EVTEST_ARG;
    week_rule_setup_bench_request(&request, caller, person, tool);
    request.args_bytes = week_rule_setup_bench_u32(len);
    memcpy(week_rule_setup_bench_payload, &request, sizeof request);
    if (len > 0u) memcpy(week_rule_setup_bench_payload + sizeof request, args, len);
    event = (evtest_event){.kind = EDITORIAL_CALL_ASKED,
                           .len = week_rule_setup_bench_u32(sizeof request) + week_rule_setup_bench_u32(len),
                           .payload = week_rule_setup_bench_payload, .time_us = 1000000};
    if (week_rule_setup_bench_kit.journal_used + WEEK_RULE_SETUP_BENCH_STEP >
        sizeof week_rule_setup_bench_journal) {
        week_rule_setup_bench_kit.journal_used = 0u;
    }
    return evtest_kit_step(&week_rule_setup_bench_kit, &event);
}

uint32_t week_rule_setup_bench_count(uint16_t kind) {
    uint32_t total = 0u;
    uint32_t count = evtest_output_count(&week_rule_setup_bench_kit.bench);
    for (uint32_t index = 0u; index < count; index++) {
        ev_head head;
        const unsigned char *payload = NULL;
        if (evtest_output(&week_rule_setup_bench_kit.bench, index, &head, &payload) && head.kind == kind) total += 1u;
    }
    return total;
}

bool week_rule_setup_bench_output(uint16_t kind, uint32_t index, ev_head *head, const unsigned char **payload) {
    uint32_t count = evtest_output_count(&week_rule_setup_bench_kit.bench);
    uint32_t seen = 0u;
    for (uint32_t at_index = 0u; at_index < count; at_index++) {
        ev_head current;
        const unsigned char *current_payload = NULL;
        if (!evtest_output(&week_rule_setup_bench_kit.bench, at_index, &current, &current_payload)) continue;
        if (current.kind != kind) continue;
        if (seen == index) {
            *head = current;
            *payload = current_payload;
            return true;
        }
        seen += 1u;
    }
    return false;
}
