#include "systems/posting/editorial/notice_setup/tests/notice_setup_bench.h"

#include <stdlib.h>
#include <string.h>

#include "rt/require.h"
#include "lib/view/rows/rows.h"

enum { SETUP_STUBS = 11, SETUP_AREA = 131072, SETUP_JOURNAL = 262144, SETUP_SCRATCH = 98304, SETUP_STEP = 65536 };


static posting_setup_state setup_owners;
static _Alignas(16) unsigned char setup_area[SETUP_AREA];
static _Alignas(16) unsigned char setup_journal[SETUP_JOURNAL];
static _Alignas(16) unsigned char setup_scratch[SETUP_SCRATCH];
static ev_selector setup_selectors[SETUP_STUBS];
static ev_module setup_modules[SETUP_STUBS];
static ev_instance setup_instances[SETUP_STUBS];
static ev_instance setup_shared[1];

static const ev_subsystem setup_subsystems[] = {
    {.name = "editorial", .catalog = &editorial_catalog, .instances = setup_instances, .instance_count = SETUP_STUBS},
    {.name = "channels", .catalog = &channels_catalog, .instances = NULL, .instance_count = 0},
};
static const ev_kind_ref setup_inputs[] = {{EDITORIAL_CALL_ASKED, &call_asked_entry},
                                           {CHANNELS_SWITCH_ASKED, &channels_switch_asked_entry}};

static const ev_system setup_system = {.name = "posting", .subsystems = setup_subsystems, .subsystem_count = 2, .shared = setup_shared,
                                       .shared_count = 1, .inputs = setup_inputs, .input_count = 2, .step_bytes = SETUP_STEP};

static ev_instance setup_stub(uint32_t index, const char *name, void *state, uint32_t bytes) {
    setup_selectors[index] = (ev_selector){.name = name, .bytes = bytes};
    setup_modules[index] = (ev_module){.name = name, .selectors = &setup_selectors[index], .selector_count = 1, .state_bytes = bytes};
    return (ev_instance){.module = &setup_modules[index], .state = state, .state_bytes = bytes};
}

static void setup_wire(void) {
    setup_instances[0] = (ev_instance){.module = &notice_setup_module};
    setup_instances[1] = setup_stub(0, "editorial.posting_alerts", posting_view_bench_alerts(), sizeof(posting_alerts_state));
    setup_instances[2] = setup_stub(1, "editorial.posts", posting_view_bench_posts(), sizeof(posts_state));
    setup_instances[3] = setup_stub(2, "editorial.publications", posting_view_bench_pubs(), sizeof(publications_book));
    setup_instances[4] = setup_stub(3, "editorial.drafting", posting_view_bench_drafting(), sizeof(drafting_state));
    setup_instances[5] = setup_stub(4, "editorial.rules", posting_view_bench_rules(), sizeof(rules_state));
    setup_instances[6] = setup_stub(5, "editorial.posting_access", notices_bench_access(), sizeof(posting_ask_access));
    setup_instances[7] = setup_stub(6, "editorial.notices", notices_bench_edit(), sizeof(notices_state));
    setup_instances[8] = setup_stub(7, "editorial.setup_owners", &setup_owners, sizeof setup_owners);
    setup_instances[9] = setup_stub(8, "editorial.pub_follow", posting_view_bench_follow(), sizeof(pub_follow_state));
    setup_instances[10] = setup_stub(9, "editorial.pub_marks", posting_view_bench_marks(), sizeof(pub_marks_state));
    setup_shared[0] = setup_stub(10, "posting.content", posting_view_bench_content(), sizeof(posting_content_state));
}

static void setup_owner(void) {
    static const char email[] = "owner@example.test";
    posting_setup_person *person = &setup_owners.people[0];
    *person = (posting_setup_person){.number = 1u, .active = 1u, .email_bytes = sizeof email - 1u};
    memcpy(person->email, email, sizeof email - 1u);
    memcpy(setup_owners.owner_emails, email, sizeof email - 1u);
    setup_owners.owner_bytes[0] = sizeof email - 1u;
    setup_owners.owner_count = 1u;
    setup_owners.owners_held = 1u;
}

static void setup_seat(evtest_kit *kit) {
    const uint16_t count = evplan_instance_count(&kit->bench.plan, 0u);
    for (uint16_t number = 0u; number < count; number++) {
        evplan_instance *found = evplan_instance_at(&kit->bench.plan, 0u, number);
        found->view.system = kit->bench.config.system_number;
        if (strcmp(found->module->name, "editorial.notice_setup") == 0) kit->bench.instance = number;
    }
}

static bool setup_plan(evtest_kit *kit) {
    evplan_args args;
    kit->bench.system = setup_system;
    kit->bench.systems[0] = &kit->bench.system;
    kit->bench.application = (ev_application){.name = "notice_setup_bench", .systems = kit->bench.systems, .system_count = 1};
    args = (evplan_args){.application = &kit->bench.application, .mode = EVWIRE_BENCH,
                         .tables = {.kinds = kit->bench.kinds, .kind_cap = EVTEST_MAX_KINDS,
                                    .refs = kit->bench.refs, .ref_cap = EVTEST_MAX_REFS,
                                    .instances = kit->bench.instances, .instance_cap = EVTEST_MAX_INSTANCES}};
    if (evplan_build(&kit->bench.plan, &args, NULL) != EVPLAN_OK) return false;
    setup_seat(kit);
    memset(setup_area, 0, sizeof setup_area);
    kit->bench.next_seq = 1u;
    return true;
}

void setup_bench_open(notice_setup_bench *bench) {
    memset(&bench->kit, 0, sizeof bench->kit);
    bench->kit.bench.config = (evtest_config){.system_name = "posting", .subsystem = &setup_subsystems[0], .shared = setup_shared,
                                              .shared_count = 1u, .module = "editorial.notice_setup", .area = setup_area,
                                              .area_bytes = sizeof setup_area, .scratch = setup_scratch,
                                              .scratch_bytes = sizeof setup_scratch, .system_number = 7u};
    bench->kit.extra = (evtest_kit_config){.journal = setup_journal, .journal_bytes = sizeof setup_journal, .step_bytes = SETUP_STEP,
                                           .inputs = setup_inputs, .input_count = 2};
    setup_wire();
    if (!setup_plan(&bench->kit)) abort();
    notices_bench_open(&bench->notices);
    memset(&setup_owners, 0, sizeof setup_owners);
    setup_owner();
}

static void setup_reply(notice_setup_bench *bench, const ev_head *head, const unsigned char *payload) {
    call_reply reply;
    core_buf_t text;
    memcpy(&reply, payload, sizeof reply);
    bench->is_error = reply.is_error;
    bench->replies += 1u;
    memset(bench->reply, 0, sizeof bench->reply);
    CORE_BUF_START(&text, bench->reply);
    rigor_require(rows_render(payload + CALL_REPLY_BYTES, head->len - CALL_REPLY_BYTES, &text) == ROWS_RENDERED);
}

static void setup_take_one(notice_setup_bench *bench, const ev_head *head, const unsigned char *payload) {
    editorial_setup_audited audit;
    if (head->kind == EDITORIAL_CALL_REPLY) setup_reply(bench, head, payload);
    if (head->kind == EDITORIAL_NOTICES_SET) memcpy(&bench->set, payload, sizeof bench->set);
    if (head->kind == EDITORIAL_NOTICES_SET) bench->sets += 1u;
    if (head->kind == EDITORIAL_SWITCH_AGREED) memcpy(&bench->agreed, payload, sizeof bench->agreed);
    if (head->kind == EDITORIAL_SWITCH_AGREED) bench->agrees += 1u;
    if (head->kind != EDITORIAL_SETUP_AUDITED) return;
    memcpy(&audit, payload, sizeof audit);
    bench->outcome = audit.outcome;
    bench->audits += 1u;
}

static void setup_take(notice_setup_bench *bench) {
    uint32_t count = evtest_output_count(&bench->kit.bench);
    bench->sets = 0u;
    bench->audits = 0u;
    bench->replies = 0u;
    bench->agrees = 0u;
    for (uint32_t index = 0; index < count; index++) {
        const unsigned char *payload = NULL;
        ev_head head;
        if (evtest_output(&bench->kit.bench, index, &head, &payload)) setup_take_one(bench, &head, payload);
    }
}

void setup_bench_ask_as(notice_setup_bench *bench, uint8_t caller, const char *args, uint32_t person) {
    static _Alignas(8) unsigned char payload[CALL_REQUEST_BYTES + SETUP_BENCH_ARGS];
    size_t len = strlen(args);
    uint32_t len_u32 = 0u;
    call_request request = {.ticket = {.conn = 9u, .person = person, .tool = POSTING_SETUP_TOOL_RULE, .caller = caller},
                                  .starts = 1u, .address = {.system = 7u, .slot = 1u}};
    evtest_event event = {.kind = EDITORIAL_CALL_ASKED, .payload = payload,
                                .time_us = NOTICES_BENCH_NOON * INT64_C(1000000)};
    if (len > SETUP_BENCH_ARGS) abort();
    memcpy(&len_u32, &len, sizeof len_u32);
    request.args_bytes = len_u32;
    event.len = CALL_REQUEST_BYTES + len_u32;
    memcpy(payload, &request, sizeof request);
    memcpy(payload + sizeof request, args, len);
    if (bench->kit.journal_used + SETUP_STEP > sizeof setup_journal) bench->kit.journal_used = 0u;
    if (evtest_kit_step(&bench->kit, &event) != EVTEST_OK) abort();
    setup_take(bench);
}

void setup_bench_ask_switch(notice_setup_bench *bench, const channels_switch_asked *asked) {
    const evtest_event event = {.kind = CHANNELS_SWITCH_ASKED, .payload = asked, .len = sizeof *asked,
                                .time_us = NOTICES_BENCH_NOON * INT64_C(1000000)};
    if (bench->kit.journal_used + SETUP_STEP > sizeof setup_journal) bench->kit.journal_used = 0u;
    if (evtest_kit_step(&bench->kit, &event) != EVTEST_OK) abort();
    setup_take(bench);
}

void setup_bench_ask(notice_setup_bench *bench, const char *args, uint32_t person) {
    setup_bench_ask_as(bench, 1u, args, person);
}
