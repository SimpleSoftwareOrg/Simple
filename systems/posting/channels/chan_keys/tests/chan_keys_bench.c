#include "systems/posting/channels/chan_keys/tests/chan_keys_bench.h"

#include <string.h>

#include "rt/require.h"
#include "lib/base/core/buf.h"
#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/view/rows/rows.h"
#include "systems/posting/foreign/posting_foreign.h"
#include "systems/venue/people/catalog/people_catalog.h"

enum { KEYS_BENCH_EVENT_BYTES = 1024 };

static chan_keys_state keys_bench_state;
static chan_setup_state keys_bench_owners;
static _Alignas(16) unsigned char keys_bench_area[CHAN_KEYS_BENCH_AREA];
static _Alignas(16) unsigned char keys_bench_journal[CHAN_KEYS_BENCH_JOURNAL];
static _Alignas(16) unsigned char keys_bench_scratch[sizeof(chan_keys_scratch) * 2u];
static _Alignas(8) unsigned char keys_bench_event[KEYS_BENCH_EVENT_BYTES];

static const ev_selector keys_bench_owner_selector[] = {
    {.name = "channels.setup_owners", .bytes = sizeof(chan_setup_state)}};

static const ev_module keys_bench_owner_module = {
    .name = "channels.setup_owners", .selectors = keys_bench_owner_selector, .selector_count = 1,
    .state_bytes = sizeof(chan_setup_state)};

static const ev_instance keys_bench_instances[] = {
    {.module = &chan_keys_module, .state = &keys_bench_state, .state_bytes = sizeof keys_bench_state},
    {.module = &keys_bench_owner_module, .state = &keys_bench_owners, .state_bytes = sizeof keys_bench_owners},
};

static const ev_subsystem keys_bench_subsystem = {
    .name = "channels", .catalog = &channels_catalog, .instances = keys_bench_instances, .instance_count = 2};

static const ev_kind_ref keys_bench_inputs[] = {
    {CHANNELS_CALL_ASKED, &call_asked_entry},
    {CHANNELS_KEY_CHANGED, &channels_key_changed_entry},
    {CHANNELS_KEY_PAGE, &channels_key_page_entry},
    {CHANNELS_STORE_SEEN, &channels_store_seen_entry},
};

static uint32_t chan_keys_bench_u32(size_t value) {
    uint32_t small = 0u;
    if (value <= UINT32_MAX) memcpy(&small, &value, sizeof small);
    return small;
}

static uint16_t chan_keys_bench_u16(size_t value) {
    uint16_t small = 0u;
    if (value <= UINT16_MAX) memcpy(&small, &value, sizeof small);
    return small;
}

static uint8_t chan_keys_bench_u8(size_t value) {
    uint8_t small = 0u;
    if (value <= UINT8_MAX) memcpy(&small, &value, sizeof small);
    return small;
}

void chan_keys_bench_reset(chan_keys_bench *bench) {
    memset(&keys_bench_state, 0, sizeof keys_bench_state);
    memset(&keys_bench_owners, 0, sizeof keys_bench_owners);
    bench->kit.journal_used = 0;
    bench->kit.bench.next_seq = 1u;
    bench->kit.bench.outputs = 0;
    memset(keys_bench_area, 0, bench->kit.bench.output_bytes);
    bench->kit.bench.output_bytes = 0;
    bench->kit.spoiled = false;
}

bool chan_keys_bench_open(chan_keys_bench *bench) {
    evwire_report report;
    evtest_config config = {.system_name = "posting", .subsystem = &keys_bench_subsystem,
                            .module = "channels.chan_keys", .area = keys_bench_area,
                            .area_bytes = sizeof keys_bench_area, .scratch = keys_bench_scratch,
                            .scratch_bytes = sizeof keys_bench_scratch, .system_number = 7u,
                            .foreign = &posting_foreign};
    evtest_kit_config extra = {.journal = keys_bench_journal, .journal_bytes = sizeof keys_bench_journal,
                               .step_bytes = CHAN_KEYS_BENCH_STEP, .inputs = keys_bench_inputs, .input_count = 4u};
    memset(bench, 0, sizeof *bench);
    chan_keys_bench_reset(bench);
    return evtest_kit_open(&bench->kit, &config, &extra, &report) == EVTEST_OK;
}

const chan_keys_state *chan_keys_bench_state(void) {
    return &keys_bench_state;
}

chan_setup_state *chan_keys_bench_owners(void) {
    return &keys_bench_owners;
}

void chan_keys_bench_add_person(uint32_t person, const char *email) {
    people_added event = {.person = person, .email_bytes = chan_keys_bench_u16(strlen(email))};
    ev_head head = {.kind = POSTING_FOREIGN_PEOPLE_ADDED, .len = chan_keys_bench_u32(sizeof event + strlen(email)), .time_us = 100};
    memcpy(keys_bench_event, &event, sizeof event);
    memcpy(keys_bench_event + sizeof event, email, strlen(email));
    rigor_require(chan_setup_fold(&keys_bench_owners, &head, keys_bench_event));
}

void chan_keys_bench_remove_person(uint32_t person) {
    people_removed event = {.person = person};
    ev_head head = {.kind = POSTING_FOREIGN_PEOPLE_REMOVED, .len = sizeof event, .time_us = 200};
    rigor_require(chan_setup_fold(&keys_bench_owners, &head, &event));
}

void chan_keys_bench_seed_owners(const char *first, const char *second) {
    people_owners_seeded event = {.count = 2u, .email_1_bytes = chan_keys_bench_u8(strlen(first)),
                                  .email_2_bytes = chan_keys_bench_u8(strlen(second))};
    size_t used = sizeof event;
    ev_head head = {.kind = POSTING_FOREIGN_PEOPLE_OWNERS_SEEDED, .time_us = 100};
    memcpy(keys_bench_event, &event, sizeof event);
    memcpy(keys_bench_event + used, first, strlen(first));
    used += strlen(first);
    memcpy(keys_bench_event + used, second, strlen(second));
    used += strlen(second);
    head.len = chan_keys_bench_u32(used);
    rigor_require(chan_setup_fold(&keys_bench_owners, &head, keys_bench_event));
}

void chan_keys_bench_seed_people(void) {
    chan_keys_bench_add_person(CHAN_KEYS_BENCH_OWNER, "first@club.example");
    chan_keys_bench_add_person(CHAN_KEYS_BENCH_STAFF, "staff@club.example");
    chan_keys_bench_add_person(CHAN_KEYS_BENCH_SECOND_OWNER, "second@club.example");
    chan_keys_bench_seed_owners("first@club.example", "second@club.example");
}

channels_key_changed chan_keys_bench_change(uint8_t key, uint8_t action, uint32_t change) {
    bool missing = action == CHANNELS_KEY_MISSING_AT_START;
    channels_key_changed event = {.at_utc = CHAN_KEYS_BENCH_DAY + (int64_t)change * 60, .change = change, .key = key,
                                  .action = action, .person = CHAN_KEYS_BENCH_OWNER};
    if (action != CHANNELS_KEY_REMOVED && !missing) {
        static const uint8_t mark[8] = {0x1A, 0x2B, 0x3C, 0x4D, 0x5E, 0x6F, 0x70, 0x81};
        memcpy(event.fingerprint, mark, sizeof mark);
        event.is_set = 1u;
        event.has_previous = change > 1u ? 1u : 0u;
    }
    if (missing || action == CHANNELS_KEY_RENEWED) event.person = 0u;
    if (missing) event.change = 0u;
    return event;
}

evtest_rc chan_keys_bench_push(chan_keys_bench *bench, const channels_key_changed *event) {
    evtest_event step = {.kind = CHANNELS_KEY_CHANGED, .len = sizeof *event, .payload = event, .time_us = 1000};
    return evtest_kit_step(&bench->kit, &step);
}

evtest_rc chan_keys_bench_store(chan_keys_bench *bench, const channels_store_seen *event) {
    evtest_event step = {.kind = CHANNELS_STORE_SEEN, .len = sizeof *event, .payload = event, .time_us = 1000};
    return evtest_kit_step(&bench->kit, &step);
}

evtest_rc chan_keys_bench_page(chan_keys_bench *bench, const char *address) {
    channels_key_page event = {.address_bytes = chan_keys_bench_u16(strlen(address))};
    evtest_event step = {.kind = CHANNELS_KEY_PAGE, .len = chan_keys_bench_u32(sizeof event + strlen(address)),
                         .payload = keys_bench_event, .time_us = 1000};
    memcpy(keys_bench_event, &event, sizeof event);
    memcpy(keys_bench_event + sizeof event, address, strlen(address));
    return evtest_kit_step(&bench->kit, &step);
}

static void chan_keys_bench_take(chan_keys_bench *bench, const ev_head *head, const unsigned char *payload) {
    core_buf_t text;
    call_reply fixed;
    if (head->kind == CHANNELS_SETUP_AUDITED && head->len == sizeof bench->audit) {
        bench->audits += 1u;
        memcpy(&bench->audit, payload, sizeof bench->audit);
    }
    if (head->kind != CHANNELS_CALL_REPLY || head->len < sizeof fixed) return;
    memcpy(&fixed, payload, sizeof fixed);
    bench->replies += 1u;
    bench->is_error = fixed.is_error;
    CORE_BUF_START(&text, bench->reply);
    if (rows_render(payload + sizeof fixed, head->len - CALL_REPLY_BYTES, &text) != ROWS_RENDERED) {
        memset(bench->reply, 0, sizeof bench->reply);
    }
}

static void chan_keys_bench_forget(chan_keys_bench *bench) {
    memset(bench->reply, 0, sizeof bench->reply);
    memset(&bench->audit, 0, sizeof bench->audit);
    bench->replies = 0u;
    bench->audits = 0u;
    bench->is_error = 0u;
}

static void chan_keys_bench_take_all(chan_keys_bench *bench) {
    for (uint32_t index = 0u; index < evtest_output_count(&bench->kit.bench); index++) {
        ev_head head;
        const unsigned char *payload = NULL;
        if (evtest_output(&bench->kit.bench, index, &head, &payload)) chan_keys_bench_take(bench, &head, payload);
    }
}

evtest_rc chan_keys_bench_ask(chan_keys_bench *bench, const chan_keys_bench_question *question) {
    uint32_t args_bytes = chan_keys_bench_u32(strlen(question->args));
    call_request request = {.ticket = {.conn = 11u, .person = question->person, .tool = question->tool,
                                       .caller = question->caller},
                            .starts = 100u, .address = {.system = 7u, .slot = CHANNELS_SCOPE}, .args_bytes = args_bytes};
    evtest_event step = {.kind = CHANNELS_CALL_ASKED, .len = CALL_REQUEST_BYTES + args_bytes,
                         .payload = keys_bench_event, .time_us = 2000};
    evtest_rc result;
    memcpy(keys_bench_event, &request, sizeof request);
    memcpy(keys_bench_event + sizeof request, question->args, args_bytes);
    chan_keys_bench_forget(bench);
    result = evtest_kit_step(&bench->kit, &step);
    chan_keys_bench_take_all(bench);
    return result;
}

evtest_rc chan_keys_bench_ask_owner(chan_keys_bench *bench, const char *args) {
    chan_keys_bench_question question = {.args = args, .person = CHAN_KEYS_BENCH_OWNER, .tool = 4u, .caller = 1u};
    return chan_keys_bench_ask(bench, &question);
}

bool chan_keys_bench_says(const chan_keys_bench *bench, const char *words) {
    return strstr(bench->reply, words) != NULL;
}

bool chan_keys_bench_holds(const void *area, size_t area_bytes, const char *words) {
    core_str_t whole = {.ptr = area, .len = area_bytes};
    return core_str_find(whole, core_str_from_cstr(words)) != CORE_NPOS;
}

bool chan_keys_bench_outputs_hold(const chan_keys_bench *bench, const char *words) {
    for (uint32_t index = 0u; index < evtest_output_count(&bench->kit.bench); index++) {
        ev_head head;
        const unsigned char *payload = NULL;
        if (!evtest_output(&bench->kit.bench, index, &head, &payload)) return true;
        if (chan_keys_bench_holds(payload, head.len, words)) return true;
    }
    return false;
}
