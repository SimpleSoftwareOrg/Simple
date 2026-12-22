#include <string.h>

#include "systems/inbox/sources/sources_setup/tests/sources_setup_bench.h"
#include "lib/view/rows/rows.h"

static telegram_in_state sources_setup_bench_tg;
static reviews_in_state sources_setup_bench_rev;
static hooks_in_state sources_setup_bench_hk;
static submit_ask_state sources_setup_bench_sub;
static sources_setup_state sources_setup_bench_mod;
static _Alignas(8) unsigned char sources_setup_bench_area_buf[SOURCES_SETUP_BENCH_AREA];
static _Alignas(8) unsigned char sources_setup_bench_journal[SOURCES_SETUP_BENCH_JOURNAL];
static _Alignas(8) unsigned char sources_setup_bench_scratch[SOURCES_SETUP_SCRATCH_BYTES];
static _Alignas(8) unsigned char sources_setup_bench_buf[CALL_REQUEST_BYTES + 4096];
static bool sources_setup_bench_has_reply;
static call_reply sources_setup_bench_reply_fixed;
static char sources_setup_bench_reply_text[8192];
static bool sources_setup_bench_has_viewed;
static sources_setup_viewed sources_setup_bench_viewed_rec;
static uint32_t sources_setup_bench_viewed_seen;
static uint32_t sources_setup_bench_enabled_seen;
static uint32_t sources_setup_bench_settings_seen;

static const ev_instance sources_setup_bench_insts[] = {
    {.module = &telegram_in_module, .state = &sources_setup_bench_tg, .state_bytes = sizeof sources_setup_bench_tg},
    {.module = &reviews_in_module, .state = &sources_setup_bench_rev, .state_bytes = sizeof sources_setup_bench_rev},
    {.module = &hooks_in_module, .state = &sources_setup_bench_hk, .state_bytes = sizeof sources_setup_bench_hk},
    {.module = &submit_ask_module, .state = &sources_setup_bench_sub, .state_bytes = sizeof sources_setup_bench_sub},
    {.module = &sources_setup_module, .state = &sources_setup_bench_mod,
     .state_bytes = sizeof sources_setup_bench_mod},
};

static const ev_subsystem sources_setup_bench_subsys = {
    .name = "sources", .catalog = &sources_catalog, .instances = sources_setup_bench_insts, .instance_count = 5};

static const ev_kind_ref sources_setup_bench_inputs[] = {
    {SOURCES_CALL_ASKED, &call_asked_entry},
};

static void sources_setup_bench_clear_obs(void) {
    sources_setup_bench_has_reply = false;
    sources_setup_bench_has_viewed = false;
    memset(&sources_setup_bench_reply_fixed, 0, sizeof sources_setup_bench_reply_fixed);
    memset(&sources_setup_bench_viewed_rec, 0, sizeof sources_setup_bench_viewed_rec);
    sources_setup_bench_viewed_seen = 0U;
    sources_setup_bench_enabled_seen = 0U;
    sources_setup_bench_settings_seen = 0U;
}

static void sources_setup_bench_record_reply(const ev_head *head, const unsigned char *payload) {
    core_buf_t render;
    call_reply fixed;
    if (head->len < sizeof fixed) return;
    memcpy(&fixed, payload, sizeof fixed);
    if (head->len != sizeof fixed + fixed.bytes) return;
    if (!core_buf_init(&render, sources_setup_bench_reply_text, sizeof sources_setup_bench_reply_text)) return;
    if (rows_render(payload + sizeof fixed, fixed.bytes, &render) != ROWS_RENDERED) return;
    {
        size_t used = core_buf_len(&render);
        uint32_t used32 = 0;
        if (used > UINT32_MAX) return;
        memcpy(&used32, &used, sizeof used32);
        fixed.bytes = used32;
    }
    sources_setup_bench_reply_fixed = fixed;
    sources_setup_bench_has_reply = true;
}

static bool sources_setup_bench_u8(size_t value, uint8_t *result) {
    if (value > UINT8_MAX || result == NULL) return false;
    memcpy(result, &value, sizeof *result);
    return true;
}

static bool sources_setup_bench_u16(size_t value, uint16_t *result) {
    if (value > UINT16_MAX || result == NULL) return false;
    memcpy(result, &value, sizeof *result);
    return true;
}

static bool sources_setup_bench_u32(size_t value, uint32_t *result) {
    if (value > UINT32_MAX || result == NULL) return false;
    memcpy(result, &value, sizeof *result);
    return true;
}

static void sources_setup_bench_note_event(uint16_t kind) {
    if (kind == SOURCES_SOURCE_ENABLED_SET) sources_setup_bench_enabled_seen += 1U;
    else if (kind == SOURCES_SETTINGS_SET || kind == SOURCES_REVIEWS_SETTINGS ||
             kind == SOURCES_HOOK_SETTINGS || kind == SOURCES_SUBMIT_SETTINGS) {
        sources_setup_bench_settings_seen += 1U;
    }
}

static void sources_setup_bench_collect(const sources_setup_bench *bench) {
    uint32_t count = evtest_output_count(&bench->kit.bench);
    for (uint32_t index = 0; index < count; index++) {
        ev_head head;
        const unsigned char *payload = NULL;
        if (!evtest_output(&bench->kit.bench, index, &head, &payload)) continue;
        if (head.kind == SOURCES_CALL_REPLY) sources_setup_bench_record_reply(&head, payload);
        else if (head.kind == SOURCES_SETUP_VIEWED && head.len == sizeof(sources_setup_viewed)) {
            memcpy(&sources_setup_bench_viewed_rec, payload, sizeof(sources_setup_viewed));
            sources_setup_bench_has_viewed = true;
            sources_setup_bench_viewed_seen += 1U;
        } else {
            sources_setup_bench_note_event(head.kind);
        }
    }
}

bool sources_setup_bench_open(sources_setup_bench *bench) {
    evtest_config config = {.system_name = "inbox", .subsystem = &sources_setup_bench_subsys,
        .foreign = &inbox_foreign, .module = "sources.sources_setup",
        .area = sources_setup_bench_area_buf, .area_bytes = sizeof sources_setup_bench_area_buf,
        .scratch = sources_setup_bench_scratch, .scratch_bytes = sizeof sources_setup_bench_scratch,
        .system_number = 8};
    evtest_kit_config extra = {.journal = sources_setup_bench_journal,
        .journal_bytes = sizeof sources_setup_bench_journal, .step_bytes = 524288,
        .inputs = sources_setup_bench_inputs, .input_count = 1};
    memset(bench, 0, sizeof *bench);
    memset(&sources_setup_bench_tg, 0, sizeof sources_setup_bench_tg);
    memset(&sources_setup_bench_rev, 0, sizeof sources_setup_bench_rev);
    memset(&sources_setup_bench_hk, 0, sizeof sources_setup_bench_hk);
    memset(&sources_setup_bench_sub, 0, sizeof sources_setup_bench_sub);
    memset(&sources_setup_bench_mod, 0, sizeof sources_setup_bench_mod);
    sources_setup_bench_clear_obs();
    bench->next_conn = 1U;
    bench->time_us = (int64_t)SOURCES_SETUP_BENCH_START_S * 1000000LL;
    return evtest_kit_open(&bench->kit, &config, &extra, NULL) == EVTEST_OK;
}

static bool sources_setup_bench_step(sources_setup_bench *bench, uint16_t kind, const void *payload, uint32_t len) {
    evtest_event event = {.kind = kind, .len = len, .payload = payload, .time_us = bench->time_us};
    if (evtest_kit_step(&bench->kit, &event) != EVTEST_OK) return false;
    sources_setup_bench_collect(bench);
    return true;
}

static bool sources_setup_bench_fold(sources_setup_bench *bench, uint16_t kind, const void *payload, uint32_t len) {
    evtest_event event = {.kind = kind, .len = len, .payload = payload,
                          .time_us = bench->time_us, .stored = true};
    return evtest_kit_fold(&bench->kit, &event) == EVTEST_OK;
}

bool sources_setup_bench_seed_owner(sources_setup_bench *bench, const char *email) {
    size_t len = strlen(email);
    people_owners_seeded event;
    uint8_t len_u8 = 0;
    uint32_t total = 0;
    memset(&event, 0, sizeof event);
    if (!sources_setup_bench_u8(len, &len_u8) || !sources_setup_bench_u32(sizeof event + len, &total)) return false;
    event.count = 1U;
    event.email_1_bytes = len_u8;
    memcpy(sources_setup_bench_buf, &event, sizeof event);
    memcpy(sources_setup_bench_buf + sizeof event, email, len);
    return sources_setup_bench_fold(bench, INBOX_FOREIGN_PEOPLE_OWNERS_SEEDED, sources_setup_bench_buf, total);
}

bool sources_setup_bench_add_person(sources_setup_bench *bench, uint32_t person, const char *name, const char *email) {
    size_t name_len = strlen(name);
    size_t email_len = strlen(email);
    uint16_t name_u16 = 0;
    uint16_t email_u16 = 0;
    uint32_t total = 0;
    people_added event;
    if (!sources_setup_bench_u16(name_len, &name_u16) || !sources_setup_bench_u16(email_len, &email_u16)) return false;
    if (!sources_setup_bench_u32(sizeof event + name_len + email_len, &total)) return false;
    event = (people_added){.person = person, .name_bytes = name_u16, .email_bytes = email_u16};
    memcpy(sources_setup_bench_buf, &event, sizeof event);
    memcpy(sources_setup_bench_buf + sizeof event, name, name_len);
    memcpy(sources_setup_bench_buf + sizeof event + name_len, email, email_len);
    return sources_setup_bench_fold(bench, INBOX_FOREIGN_PEOPLE_ADDED, sources_setup_bench_buf, total);
}

bool sources_setup_bench_remove_person(sources_setup_bench *bench, uint32_t person) {
    people_removed event = {.person = person};
    return sources_setup_bench_fold(bench, INBOX_FOREIGN_PEOPLE_REMOVED, &event, sizeof event);
}

bool sources_setup_bench_call(sources_setup_bench *bench, const sources_setup_call_spec *spec) {
    size_t len = strlen(spec->args_json);
    uint32_t len_u32 = 0;
    uint32_t total = 0;
    call_request req;
    sources_setup_bench_clear_obs();
    if (!sources_setup_bench_u32(len, &len_u32) || !sources_setup_bench_u32(sizeof req + len, &total)) return false;
    if (total > sizeof sources_setup_bench_buf) return false;
    req = (call_request){.ticket = {.conn = bench->next_conn, .person = spec->person,
                                    .tool = spec->tool, .caller = spec->caller},
                         .starts = 1U, .address = {.system = 8U, .slot = 2U}, .args_bytes = len_u32};
    bench->next_conn += 1U;
    memcpy(sources_setup_bench_buf, &req, sizeof req);
    if (len_u32 > 0U) memcpy(sources_setup_bench_buf + sizeof req, spec->args_json, len_u32);
    return sources_setup_bench_step(bench, SOURCES_CALL_ASKED, sources_setup_bench_buf, total);
}

bool sources_setup_bench_last_reply(call_reply *fixed, char *text, size_t cap) {
    size_t len = strlen(sources_setup_bench_reply_text);
    if (!sources_setup_bench_has_reply || len >= cap) return false;
    if (fixed != NULL) *fixed = sources_setup_bench_reply_fixed;
    memcpy(text, sources_setup_bench_reply_text, len + 1U);
    return true;
}

bool sources_setup_bench_last_viewed(sources_setup_viewed *viewed) {
    if (!sources_setup_bench_has_viewed) return false;
    if (viewed != NULL) *viewed = sources_setup_bench_viewed_rec;
    return true;
}

uint32_t sources_setup_bench_viewed_count(void) { return sources_setup_bench_viewed_seen; }
uint32_t sources_setup_bench_enabled_count(void) { return sources_setup_bench_enabled_seen; }
uint32_t sources_setup_bench_settings_count(void) { return sources_setup_bench_settings_seen; }
const telegram_in_poll *sources_setup_bench_telegram(void) { return &sources_setup_bench_tg.poll; }
const reviews_in_poll *sources_setup_bench_reviews(void) { return &sources_setup_bench_rev.poll; }
const hooks_in_book *sources_setup_bench_hooks(void) { return &sources_setup_bench_hk.book; }
const submit_ask_book *sources_setup_bench_submit(void) { return &sources_setup_bench_sub.book; }
const sources_setup_audit_book *sources_setup_bench_audit(void) { return &sources_setup_bench_mod.audit; }
const sources_setup_config_book *sources_setup_bench_config(void) { return &sources_setup_bench_mod.config; }

void sources_setup_bench_hex(const uint8_t *bytes, size_t count, char *out) {
    static const char digits[] = "0123456789abcdef";
    for (size_t index = 0; index < count; index++) {
        out[index * 2U] = digits[(bytes[index] >> 4U) & 0x0FU];
        out[index * 2U + 1U] = digits[bytes[index] & 0x0FU];
    }
    out[count * 2U] = '\0';
}

typedef struct sources_setup_audit_saved_state {
    telegram_in_poll telegram;
    reviews_in_poll reviews;
    hooks_in_book hooks;
    submit_ask_book submit;
    sources_setup_config_book config;
    sources_setup_roles_book roles;
} sources_setup_audit_saved_state;

static sources_setup_audit_saved_state sources_setup_audit_saved;
static _Alignas(8) unsigned char sources_setup_audit_raw_buf[1024];

bool sources_setup_audit_open(sources_setup_bench *bench) {
    if (!sources_setup_bench_open(bench)) return false;
    if (!sources_setup_bench_seed_owner(bench, "owner-src@example.invalid")) return false;
    if (!sources_setup_bench_add_person(bench, 1, "Owner One", "owner-src@example.invalid")) return false;
    if (!sources_setup_bench_add_person(bench, 2, "Staff Two", "staff-src@example.invalid")) return false;
    if (!sources_setup_bench_add_person(bench, 3, "Gone Three", "gone-src@example.invalid")) return false;
    return sources_setup_bench_remove_person(bench, 3);
}

bool sources_setup_audit_call(sources_setup_bench *bench, uint16_t tool, const char *args) {
    sources_setup_call_spec spec = {.caller = CALL_CALLER_PERSON, .person = 1U, .tool = tool, .args_json = args};
    return sources_setup_bench_call(bench, &spec);
}

bool sources_setup_audit_call_as(sources_setup_bench *bench, const sources_setup_audit_actor *actor,
                                 uint16_t tool, const char *args) {
    sources_setup_call_spec spec = {.caller = actor->caller, .person = actor->person, .tool = tool,
                                    .args_json = args};
    return sources_setup_bench_call(bench, &spec);
}

bool sources_setup_audit_raw_call(sources_setup_bench *bench, const call_request *request,
                                  const char *tail, uint32_t tail_bytes) {
    evtest_event event = {.kind = SOURCES_CALL_ASKED, .time_us = bench->time_us, .stored = false};
    if (tail_bytes > sizeof sources_setup_audit_raw_buf - sizeof *request) return false;
    memcpy(sources_setup_audit_raw_buf, request, sizeof *request);
    if (tail_bytes > 0U) {
        if (tail == NULL) return false;
        memcpy(sources_setup_audit_raw_buf + sizeof *request, tail, tail_bytes);
    }
    event.payload = sources_setup_audit_raw_buf;
    event.len = CALL_REQUEST_BYTES + tail_bytes;
    return evtest_kit_step(&bench->kit, &event) == EVTEST_OK;
}

bool sources_setup_audit_roles_copy(const sources_setup_bench *bench, sources_setup_roles_book *copy) {
    uint32_t bytes = 0;
    const void *roles = evtest_state(&bench->kit.bench, "sources.setup_roles", &bytes);
    if (roles == NULL || bytes != sizeof *copy) return false;
    memcpy(copy, roles, sizeof *copy);
    return true;
}

bool sources_setup_audit_save(const sources_setup_bench *bench) {
    if (!sources_setup_audit_roles_copy(bench, &sources_setup_audit_saved.roles)) return false;
    sources_setup_audit_saved.telegram = *sources_setup_bench_telegram();
    sources_setup_audit_saved.reviews = *sources_setup_bench_reviews();
    sources_setup_audit_saved.hooks = *sources_setup_bench_hooks();
    sources_setup_audit_saved.submit = *sources_setup_bench_submit();
    sources_setup_audit_saved.config = *sources_setup_bench_config();
    return true;
}

bool sources_setup_audit_unchanged(const sources_setup_bench *bench) {
    if (memcmp(&sources_setup_audit_saved.telegram, sources_setup_bench_telegram(),
               sizeof sources_setup_audit_saved.telegram) != 0) return false;
    if (memcmp(&sources_setup_audit_saved.reviews, sources_setup_bench_reviews(),
               sizeof sources_setup_audit_saved.reviews) != 0) return false;
    if (memcmp(&sources_setup_audit_saved.hooks, sources_setup_bench_hooks(),
               sizeof sources_setup_audit_saved.hooks) != 0) return false;
    if (memcmp(&sources_setup_audit_saved.submit, sources_setup_bench_submit(),
               sizeof sources_setup_audit_saved.submit) != 0) return false;
    if (memcmp(&sources_setup_audit_saved.config, sources_setup_bench_config(),
               sizeof sources_setup_audit_saved.config) != 0) return false;
    {
        uint32_t bytes = 0;
        const void *roles = evtest_state(&bench->kit.bench, "sources.setup_roles", &bytes);
        if (roles == NULL || bytes != sizeof sources_setup_audit_saved.roles) return false;
        return memcmp(&sources_setup_audit_saved.roles, roles, bytes) == 0;
    }
}

uint32_t sources_setup_audit_kind_count(const sources_setup_bench *bench, uint16_t kind) {
    uint32_t count = evtest_output_count(&bench->kit.bench);
    uint32_t found = 0;
    for (uint32_t index = 0; index < count; index++) {
        ev_head head;
        const unsigned char *payload = NULL;
        if (!evtest_output(&bench->kit.bench, index, &head, &payload)) continue;
        if (head.kind == kind) found += 1U;
    }
    return found;
}

bool sources_setup_audit_only_reply_viewed(const sources_setup_bench *bench) {
    uint32_t total = evtest_output_count(&bench->kit.bench);
    return total == 2U && sources_setup_audit_kind_count(bench, SOURCES_CALL_REPLY) == 1U &&
           sources_setup_audit_kind_count(bench, SOURCES_SETUP_VIEWED) == 1U;
}

static bool sources_setup_audit_decode_reply(const unsigned char *payload, uint32_t len,
                                             call_reply *fixed, core_buf_t *render) {
    call_reply record;
    if (len < sizeof record) return false;
    memcpy(&record, payload, sizeof record);
    if (len != sizeof record + record.bytes) return false;
    if (rows_render(payload + sizeof record, record.bytes, render) != ROWS_RENDERED) return false;
    *fixed = record;
    return true;
}

bool sources_setup_audit_last_reply(const sources_setup_bench *bench, call_reply *fixed,
                                    char *text, size_t cap) {
    uint32_t count = evtest_output_count(&bench->kit.bench);
    uint32_t found = 0;
    call_reply record;
    core_buf_t render;
    if (!core_buf_init(&render, text, cap)) return false;
    for (uint32_t index = 0; index < count; index++) {
        ev_head head;
        const unsigned char *payload = NULL;
        if (!evtest_output(&bench->kit.bench, index, &head, &payload)) continue;
        if (head.kind != SOURCES_CALL_REPLY) continue;
        if (!sources_setup_audit_decode_reply(payload, head.len, &record, &render)) return false;
        found += 1U;
        if (fixed != NULL) *fixed = record;
    }
    return found == 1U;
}

bool sources_setup_audit_last_viewed(const sources_setup_bench *bench, sources_setup_viewed *viewed) {
    uint32_t count = evtest_output_count(&bench->kit.bench);
    uint32_t found = 0;
    for (uint32_t index = 0; index < count; index++) {
        ev_head head;
        const unsigned char *payload = NULL;
        if (!evtest_output(&bench->kit.bench, index, &head, &payload)) continue;
        if (head.kind != SOURCES_SETUP_VIEWED) continue;
        if (head.len != sizeof *viewed) return false;
        memcpy(viewed, payload, sizeof *viewed);
        found += 1U;
    }
    return found == 1U;
}

static bool sources_setup_audit_reply_matches(const sources_setup_bench *bench,
                                               const sources_setup_audit_case *spec) {
    call_reply fixed;
    static char reply_text[1024];
    if (!sources_setup_audit_last_reply(bench, &fixed, reply_text, sizeof reply_text)) return false;
    if (fixed.is_error != 1U) return false;
    return strcmp(reply_text, spec->reply) == 0;
}

static bool sources_setup_audit_viewed_matches(const sources_setup_bench *bench,
                                               const sources_setup_audit_case *spec) {
    sources_setup_viewed viewed;
    if (!sources_setup_audit_last_viewed(bench, &viewed)) return false;
    if (viewed.outcome != spec->outcome) return false;
    if ((uint64_t)viewed.action != (uint64_t)spec->tool - 1U) return false;
    if (viewed.caller != 1U) return false;
    return viewed.person == 1U;
}

bool sources_setup_audit_refuse(void *test, sources_setup_bench *bench,
                                const sources_setup_audit_case *spec) {
    (void)test;
    if (!sources_setup_audit_save(bench)) return false;
    if (!sources_setup_audit_call(bench, spec->tool, spec->args)) return false;
    if (!sources_setup_audit_reply_matches(bench, spec)) return false;
    if (!sources_setup_audit_viewed_matches(bench, spec)) return false;
    if (!sources_setup_audit_only_reply_viewed(bench)) return false;
    return sources_setup_audit_unchanged(bench);
}
