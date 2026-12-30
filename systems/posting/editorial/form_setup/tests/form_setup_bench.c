#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/view/rows/rows.h"
#include "systems/posting/editorial/form_setup/tests/form_setup_bench.h"

static _Alignas(16) unsigned char form_setup_bench_area[524288];
static _Alignas(16) unsigned char form_setup_bench_journal[524288];
static _Alignas(16) unsigned char form_setup_bench_scratch[32768];
static _Alignas(16) unsigned char form_setup_bench_payload[CALL_REQUEST_BYTES + 4096];
static posting_setup_state form_setup_bench_owners_state;
static posting_content_state form_setup_bench_content_state;
static drafting_state form_setup_bench_drafting_state;
static rules_state form_setup_bench_rules_state;
static char form_setup_bench_text[FORM_SETUP_BENCH_REPLY];
static evtest_kit form_setup_bench_kit;

static const ev_selector form_setup_bench_owner_sel[] = {
    {.name = "editorial.setup_owners", .bytes = sizeof(posting_setup_state)}};
static const ev_selector form_setup_bench_content_sel[] = {
    {.name = "posting.content", .bytes = sizeof(posting_content_state)}};

static const ev_selector form_setup_bench_drafting_sel[] = {
    {.name = "editorial.drafting", .bytes = sizeof(drafting_state)}};
static const ev_selector form_setup_bench_rules_sel[] = {
    {.name = "editorial.rules", .bytes = sizeof(rules_state)}};

static const ev_module form_setup_bench_owner_stub = {
    .name = "editorial.owner_stub", .selectors = form_setup_bench_owner_sel, .selector_count = 1,
    .state_bytes = sizeof(posting_setup_state)};
static const ev_module form_setup_bench_drafting_stub = {
    .name = "editorial.drafting", .selectors = form_setup_bench_drafting_sel, .selector_count = 1,
    .state_bytes = sizeof(drafting_state)};
static const ev_module form_setup_bench_rules_stub = {
    .name = "editorial.rules_stub", .selectors = form_setup_bench_rules_sel, .selector_count = 1,
    .state_bytes = sizeof(rules_state)};
static const ev_module form_setup_bench_content_stub = {
    .name = "posting.content", .selectors = form_setup_bench_content_sel, .selector_count = 1,
    .state_bytes = sizeof(posting_content_state)};

static const ev_instance form_setup_bench_shared[] = {
    {.module = &form_setup_bench_content_stub, .state = &form_setup_bench_content_state,
     .state_bytes = sizeof form_setup_bench_content_state},
};

static const ev_instance form_setup_bench_instances[] = {
    {.module = &form_setup_module},
    {.module = &form_setup_bench_owner_stub, .state = &form_setup_bench_owners_state,
     .state_bytes = sizeof form_setup_bench_owners_state},
    {.module = &form_setup_bench_drafting_stub, .state = &form_setup_bench_drafting_state,
     .state_bytes = sizeof form_setup_bench_drafting_state},
    {.module = &form_setup_bench_rules_stub, .state = &form_setup_bench_rules_state,
     .state_bytes = sizeof form_setup_bench_rules_state},
};

static const ev_subsystem form_setup_bench_subsystem = {
    .name = "editorial",
    .catalog = &editorial_catalog,
    .instances = form_setup_bench_instances,
    .instance_count = sizeof form_setup_bench_instances / sizeof form_setup_bench_instances[0],
};

static const ev_kind_ref form_setup_bench_inputs[] = {
    {EDITORIAL_CALL_ASKED, &call_asked_entry},
};

static uint8_t form_setup_bench_u8(size_t value) {
    uint8_t out = 0u;
    if (value > UINT8_MAX) return 0u;
    memcpy(&out, &value, sizeof out);
    return out;
}

static uint32_t form_setup_bench_u32(size_t value) {
    uint32_t out = 0u;
    if (value > UINT32_MAX) return 0u;
    memcpy(&out, &value, sizeof out);
    return out;
}

static void form_setup_bench_seed_owner(void) {
    static const char email[] = "owner@example.test";
    posting_setup_person *person = &form_setup_bench_owners_state.people[0];
    person->number = 1u;
    person->active = 1u;
    person->email_bytes = form_setup_bench_u8(sizeof email - 1u);
    memcpy(person->email, email, sizeof email - 1u);
    form_setup_bench_owners_state.owner_count = 1u;
    form_setup_bench_owners_state.owner_bytes[0] = form_setup_bench_u8(sizeof email - 1u);
    memcpy(form_setup_bench_owners_state.owner_emails, email, sizeof email - 1u);
    form_setup_bench_owners_state.owners_held = 1u;
}

bool form_setup_bench_open(void) {
    evtest_config config = {.system_name = "posting", .subsystem = &form_setup_bench_subsystem,
                            .shared = form_setup_bench_shared, .shared_count = 1u,
                            .module = "editorial.form_setup", .area = form_setup_bench_area,
                            .area_bytes = sizeof form_setup_bench_area, .scratch = form_setup_bench_scratch,
                            .scratch_bytes = sizeof form_setup_bench_scratch, .system_number = 7u};
    evtest_kit_config extra = {.journal = form_setup_bench_journal, .journal_bytes = sizeof form_setup_bench_journal,
                               .step_bytes = FORM_SETUP_BENCH_STEP, .inputs = form_setup_bench_inputs,
                               .input_count = 1u};
    memset(&form_setup_bench_owners_state, 0, sizeof form_setup_bench_owners_state);
    memset(&form_setup_bench_content_state, 0, sizeof form_setup_bench_content_state);
    memset(&form_setup_bench_drafting_state, 0, sizeof form_setup_bench_drafting_state);
    rules_state_init(&form_setup_bench_rules_state);
    memset(&form_setup_bench_kit, 0, sizeof form_setup_bench_kit);
    if (evtest_kit_open(&form_setup_bench_kit, &config, &extra, NULL) != EVTEST_OK) return false;
    form_setup_bench_seed_owner();
    return true;
}

drafting_state *form_setup_bench_drafting(void) { return &form_setup_bench_drafting_state; }

posting_content_state *form_setup_bench_content(void) { return &form_setup_bench_content_state; }

rules_state *form_setup_bench_rules(void) { return &form_setup_bench_rules_state; }

void form_setup_bench_route(uint16_t route_id, uint8_t channel, const char *lang) {
    posting_route_row *row = &form_setup_bench_content_state.places.routes[route_id - 1u];
    row->used = 1u;
    row->route_id = route_id;
    row->channel = channel;
    row->enabled = 1u;
    memcpy(row->lang, lang, POSTING_ROUTE_LANG_BYTES);
}

void form_setup_bench_channel(uint8_t channel, const editorial_channel_desc *desc) {
    form_setup_bench_content_state.channels[channel - 1u].has_desc = 1u;
    form_setup_bench_content_state.channels[channel - 1u].desc = *desc;
}

evtest_rc form_setup_bench_call_as(uint8_t caller, const char *args, uint32_t person, uint16_t tool) {
    call_request request = {.starts = 1u, .ticket = {.conn = 9u, .person = person, .tool = tool, .caller = caller},
                            .address = {.system = 7u, .slot = 1u}};
    size_t len = strlen(args);
    evtest_event event;
    if (len > 4096u) return EVTEST_ARG;
    request.args_bytes = form_setup_bench_u32(len);
    memcpy(form_setup_bench_payload, &request, sizeof request);
    memcpy(form_setup_bench_payload + sizeof request, args, len);
    event = (evtest_event){.kind = EDITORIAL_CALL_ASKED,
                           .len = form_setup_bench_u32(sizeof request) + form_setup_bench_u32(len),
                           .payload = form_setup_bench_payload, .time_us = 1000000};
    if (form_setup_bench_kit.journal_used + FORM_SETUP_BENCH_STEP > sizeof form_setup_bench_journal) {
        form_setup_bench_kit.journal_used = 0u;
    }
    return evtest_kit_step(&form_setup_bench_kit, &event);
}

evtest_rc form_setup_bench_call(const char *args, uint32_t person, uint16_t tool) {
    return form_setup_bench_call_as(1u, args, person, tool);
}

evtest_rc form_setup_bench_submit(const char *args) {
    return form_setup_bench_call(args, 1u, 18u);
}

uint32_t form_setup_bench_count(uint16_t kind) {
    uint32_t total = 0u;
    for (uint32_t index = 0u; index < evtest_output_count(&form_setup_bench_kit.bench); index++) {
        ev_head head;
        const unsigned char *payload = NULL;
        if (evtest_output(&form_setup_bench_kit.bench, index, &head, &payload) && head.kind == kind) total += 1u;
    }
    return total;
}

bool form_setup_bench_output(uint16_t kind, ev_head *head, const unsigned char **payload) {
    return form_setup_bench_output_at(kind, 0u, head, payload);
}

bool form_setup_bench_output_at(uint16_t kind, uint32_t index, ev_head *head, const unsigned char **payload) {
    uint32_t count = evtest_output_count(&form_setup_bench_kit.bench);
    uint32_t seen = 0u;
    for (uint32_t slot = 0u; slot < count; slot++) {
        ev_head current;
        const unsigned char *current_payload = NULL;
        if (!evtest_output(&form_setup_bench_kit.bench, slot, &current, &current_payload)) continue;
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

static bool form_setup_bench_reply_of(call_reply *reply, const unsigned char **tail, uint32_t *bytes) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (!form_setup_bench_output(EDITORIAL_CALL_REPLY, &head, &payload) || head.len < sizeof *reply) return false;
    memcpy(reply, payload, sizeof *reply);
    *tail = payload + sizeof *reply;
    *bytes = head.len - form_setup_bench_u32(sizeof *reply);
    return true;
}

const char *form_setup_bench_reply(void) {
    call_reply reply;
    const unsigned char *tail = NULL;
    uint32_t bytes = 0u;
    memset(form_setup_bench_text, 0, sizeof form_setup_bench_text);
    core_buf_t text;
    if (!form_setup_bench_reply_of(&reply, &tail, &bytes)) return "";
    if (!core_buf_init(&text, form_setup_bench_text, sizeof form_setup_bench_text)) return "";
    return rows_render(tail, bytes, &text) == ROWS_RENDERED ? form_setup_bench_text : "";
}

bool form_setup_bench_failed(void) {
    call_reply reply;
    const unsigned char *tail = NULL;
    uint32_t bytes = 0u;
    return form_setup_bench_reply_of(&reply, &tail, &bytes) && reply.is_error != 0u;
}

bool form_setup_bench_audit(editorial_setup_audited *audit) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (form_setup_bench_count(EDITORIAL_SETUP_AUDITED) != 1u) return false;
    if (!form_setup_bench_output(EDITORIAL_SETUP_AUDITED, &head, &payload) || head.len != sizeof *audit) return false;
    memcpy(audit, payload, sizeof *audit);
    return true;
}
