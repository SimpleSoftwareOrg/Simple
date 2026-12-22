#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/inbox/sources/sources_setup/tests/sources_setup_bench.h"

static sources_setup_bench sources_setup_fuzz_b;
static char sources_setup_fuzz_json[512];
static _Alignas(8) unsigned char sources_setup_audit_fuzz_buf[1024];
static _Alignas(8) unsigned char sources_setup_audit_fuzz_call[CALL_REQUEST_BYTES + 512];
static submit_ask_state sources_setup_audit_fuzz_submit;
static hooks_in_state sources_setup_audit_fuzz_hooks;
static telegram_in_state sources_setup_audit_fuzz_telegram;

static const char sources_setup_audit_fuzz_hooks_args[] =
    "{\"source\":\"hooks\",\"product\":1,\"account_hash\":\""
    "ffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff\"}";
static const char sources_setup_audit_fuzz_telegram_args[] =
    "{\"source\":\"telegram\",\"chat_hash\":\""
    "ffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff\"}";

static uint8_t sources_setup_fuzz_take(const uint8_t *data, size_t size, size_t *pos) {
    if (*pos >= size) return 0U;
    uint8_t byte = data[*pos];
    *pos += 1U;
    return byte;
}

static void sources_setup_audit_fuzz_fill(const uint8_t *data, size_t size, size_t *pos, uint32_t count) {
    for (uint32_t index = 0; index < count && index < sizeof sources_setup_audit_fuzz_buf - 8U; index++) {
        sources_setup_audit_fuzz_buf[8U + index] = sources_setup_fuzz_take(data, size, pos);
    }
}

static bool sources_setup_audit_fuzz_fold(sources_setup_bench *bench, uint16_t kind, uint32_t len) {
    evtest_event event = {.kind = kind, .len = len, .payload = sources_setup_audit_fuzz_buf,
                          .time_us = bench->time_us, .stored = true};
    return evtest_kit_fold(&bench->kit, &event) == EVTEST_OK;
}

static void sources_setup_audit_fuzz_normal(sources_setup_bench *bench, const uint8_t *data, size_t size,
                                            size_t *pos) {
    uint8_t caller = (uint8_t)((sources_setup_fuzz_take(data, size, pos) % 3U) + 1U);
    uint32_t person = sources_setup_fuzz_take(data, size, pos) % 5U;
    uint16_t tool = (uint16_t)(1U + (sources_setup_fuzz_take(data, size, pos) % 6U));
    size_t json_len = size > *pos ? size - *pos : 0U;
    if (json_len > sizeof sources_setup_fuzz_json - 1U) json_len = sizeof sources_setup_fuzz_json - 1U;
    for (size_t index = 0; index < json_len; index++) {
        uint8_t byte = data[*pos + index];
        sources_setup_fuzz_json[index] = (byte == 0U) ? ' ' : (char)byte;
    }
    sources_setup_fuzz_json[json_len] = '\0';
    {
        sources_setup_call_spec call = {.caller = caller, .person = person, .tool = tool,
                                        .args_json = sources_setup_fuzz_json};
        (void)sources_setup_bench_call(bench, &call);
    }
}

static void sources_setup_audit_fuzz_raw(sources_setup_bench *bench, const uint8_t *data, size_t size,
                                         size_t *pos) {
    call_request request = {.starts = 1U};
    evtest_event event = {.kind = SOURCES_CALL_ASKED, .time_us = bench->time_us, .stored = false};
    uint8_t overlong;
    size_t tail_len;
    uint32_t tail_bytes;
    request.ticket.conn = 1U;
    request.ticket.person = sources_setup_fuzz_take(data, size, pos) % 6U;
    request.ticket.tool = sources_setup_fuzz_take(data, size, pos);
    request.ticket.caller = sources_setup_fuzz_take(data, size, pos);
    request.ticket.reserved = (uint8_t)(sources_setup_fuzz_take(data, size, pos) % 2U);
    request.address.system = sources_setup_fuzz_take(data, size, pos) % 20U;
    request.address.slot = sources_setup_fuzz_take(data, size, pos) % 5U;
    overlong = sources_setup_fuzz_take(data, size, pos);
    tail_len = size > *pos ? size - *pos : 0U;
    if (tail_len > sizeof sources_setup_audit_fuzz_call - CALL_REQUEST_BYTES) {
        tail_len = sizeof sources_setup_audit_fuzz_call - CALL_REQUEST_BYTES;
    }
    tail_bytes = (uint32_t)tail_len;
    request.args_bytes = overlong % 4U == 0U ? CALL_ARGS_MAX + 1U : tail_bytes;
    memcpy(sources_setup_audit_fuzz_call, &request, sizeof request);
    if (tail_len > 0U) memcpy(sources_setup_audit_fuzz_call + sizeof request, data + *pos, tail_len);
    event.payload = sources_setup_audit_fuzz_call;
    event.len = (uint32_t)sizeof request + tail_bytes;
    (void)evtest_kit_step(&bench->kit, &event);
}

static void sources_setup_audit_fuzz_people(sources_setup_bench *bench, const uint8_t *data, size_t size,
                                            size_t *pos) {
    uint8_t kind = sources_setup_fuzz_take(data, size, pos) % 4U;
    uint32_t person = sources_setup_fuzz_take(data, size, pos);
    uint8_t name_bytes = sources_setup_fuzz_take(data, size, pos) % 70U;
    uint8_t email_bytes = sources_setup_fuzz_take(data, size, pos) % 70U;
    uint32_t tail_bytes = name_bytes + email_bytes;
    memset(sources_setup_audit_fuzz_buf, 0, sizeof sources_setup_audit_fuzz_buf);
    if (kind == 0U) {
        people_added event = {.person = person, .name_bytes = name_bytes, .email_bytes = email_bytes};
        memcpy(sources_setup_audit_fuzz_buf, &event, sizeof event);
        sources_setup_audit_fuzz_fill(data, size, pos, tail_bytes);
        (void)sources_setup_audit_fuzz_fold(bench, INBOX_FOREIGN_PEOPLE_ADDED, sizeof event + tail_bytes);
    } else if (kind == 1U) {
        people_named event = {.person = person, .name_bytes = name_bytes};
        memcpy(sources_setup_audit_fuzz_buf, &event, sizeof event);
        sources_setup_audit_fuzz_fill(data, size, pos, name_bytes);
        (void)sources_setup_audit_fuzz_fold(bench, INBOX_FOREIGN_PEOPLE_NAMED, sizeof event + name_bytes);
    } else if (kind == 2U) {
        people_email_set event = {.person = person, .email_bytes = email_bytes};
        memcpy(sources_setup_audit_fuzz_buf, &event, sizeof event);
        sources_setup_audit_fuzz_fill(data, size, pos, email_bytes);
        (void)sources_setup_audit_fuzz_fold(bench, INBOX_FOREIGN_PEOPLE_EMAIL_SET, sizeof event + email_bytes);
    } else {
        people_removed event = {.person = person};
        memcpy(sources_setup_audit_fuzz_buf, &event, sizeof event);
        (void)sources_setup_audit_fuzz_fold(bench, INBOX_FOREIGN_PEOPLE_REMOVED, sizeof event);
    }
}

static void sources_setup_audit_fuzz_owners(sources_setup_bench *bench, const uint8_t *data, size_t size,
                                            size_t *pos) {
    people_owners_seeded event;
    uint32_t tail_bytes;
    memset(&event, 0, sizeof event);
    event.count = (uint8_t)(sources_setup_fuzz_take(data, size, pos) % 6U);
    event.email_1_bytes = (uint8_t)(sources_setup_fuzz_take(data, size, pos) % 70U);
    event.email_2_bytes = (uint8_t)(sources_setup_fuzz_take(data, size, pos) % 70U);
    event.email_3_bytes = (uint8_t)(sources_setup_fuzz_take(data, size, pos) % 70U);
    event.email_4_bytes = (uint8_t)(sources_setup_fuzz_take(data, size, pos) % 70U);
    event.reserved[0] = (uint8_t)(sources_setup_fuzz_take(data, size, pos) % 2U);
    tail_bytes = (uint32_t)event.email_1_bytes + event.email_2_bytes + event.email_3_bytes + event.email_4_bytes;
    if (tail_bytes > sizeof sources_setup_audit_fuzz_buf - sizeof event) return;
    memset(sources_setup_audit_fuzz_buf, 0, sizeof sources_setup_audit_fuzz_buf);
    memcpy(sources_setup_audit_fuzz_buf, &event, sizeof event);
    sources_setup_audit_fuzz_fill(data, size, pos, tail_bytes);
    (void)sources_setup_audit_fuzz_fold(bench, INBOX_FOREIGN_PEOPLE_OWNERS_SEEDED, sizeof event + tail_bytes);
}

static void sources_setup_audit_fuzz_audit(sources_setup_bench *bench, const uint8_t *data, size_t size,
                                           size_t *pos) {
    sources_setup_viewed event;
    memset(&event, 0, sizeof event);
    event.conn = sources_setup_fuzz_take(data, size, pos);
    event.person = sources_setup_fuzz_take(data, size, pos);
    event.items = (uint16_t)(sources_setup_fuzz_take(data, size, pos) % 8U);
    event.action = (uint8_t)(sources_setup_fuzz_take(data, size, pos) % 6U);
    event.outcome = (uint8_t)(sources_setup_fuzz_take(data, size, pos) % 6U);
    event.caller = (uint8_t)(sources_setup_fuzz_take(data, size, pos) % 5U);
    memset(sources_setup_audit_fuzz_buf, 0, sizeof sources_setup_audit_fuzz_buf);
    memcpy(sources_setup_audit_fuzz_buf, &event, sizeof event);
    (void)sources_setup_audit_fuzz_fold(bench, SOURCES_SETUP_VIEWED, sizeof event);
}

static void sources_setup_audit_fuzz_config(sources_setup_bench *bench, const uint8_t *data, size_t size,
                                            size_t *pos) {
    memset(sources_setup_audit_fuzz_buf, 0, sizeof sources_setup_audit_fuzz_buf);
    if (sources_setup_fuzz_take(data, size, pos) % 2U == 0U) {
        sources_source_enabled_set event = {.channel = sources_setup_fuzz_take(data, size, pos),
                                            .enabled = (uint8_t)(sources_setup_fuzz_take(data, size, pos) % 3U)};
        memcpy(sources_setup_audit_fuzz_buf, &event, sizeof event);
        (void)sources_setup_audit_fuzz_fold(bench, SOURCES_SOURCE_ENABLED_SET, sizeof event);
    } else {
        sources_submit_settings event;
        memset(&event, 0, sizeof event);
        event.worker_count = (uint8_t)(sources_setup_fuzz_take(data, size, pos) % 6U);
        event.rate_per_hour = sources_setup_fuzz_take(data, size, pos);
        event.max_text_bytes = sources_setup_fuzz_take(data, size, pos);
        event.workers[0] = sources_setup_fuzz_take(data, size, pos);
        memcpy(sources_setup_audit_fuzz_buf, &event, sizeof event);
        (void)sources_setup_audit_fuzz_fold(bench, SOURCES_SUBMIT_SETTINGS, sizeof event);
    }
}

static void sources_setup_audit_fuzz_cap_submit(sources_setup_bench *bench) {
    sources_setup_call_spec call = {.caller = CALL_CALLER_PERSON, .person = 1U, .tool = 4U,
                                    .args_json = "{\"source\":\"submit\",\"site\":\"new\"}"};
    memset(&sources_setup_audit_fuzz_submit, 0, sizeof sources_setup_audit_fuzz_submit);
    for (uint32_t index = 0; index < SOURCES_SUBMIT_SITES_MAX; index++) {
        memcpy(sources_setup_audit_fuzz_submit.book.sites[index].name, "old", 3U);
        sources_setup_audit_fuzz_submit.book.sites[index].name_bytes = 3U;
        sources_setup_audit_fuzz_submit.book.sites[index].used = 1U;
    }
    for (uint32_t index = 0; index < SOURCES_SUBMIT_WORKERS_MAX; index++) {
        sources_setup_audit_fuzz_submit.book.workers[index][0] = (uint8_t)(index + 1U);
    }
    sources_setup_audit_fuzz_submit.book.site_count = SOURCES_SUBMIT_SITES_MAX;
    sources_setup_audit_fuzz_submit.book.worker_count = SOURCES_SUBMIT_WORKERS_MAX;
    (void)evtest_kit_preset(&bench->kit, "sources.submit_ask", &sources_setup_audit_fuzz_submit.book,
                            sizeof sources_setup_audit_fuzz_submit.book);
    (void)sources_setup_bench_call(bench, &call);
}

static void sources_setup_audit_fuzz_cap_hooks(sources_setup_bench *bench) {
    sources_setup_call_spec call = {.caller = CALL_CALLER_PERSON, .person = 1U, .tool = 4U,
                                    .args_json = sources_setup_audit_fuzz_hooks_args};
    memset(&sources_setup_audit_fuzz_hooks, 0, sizeof sources_setup_audit_fuzz_hooks);
    for (uint32_t index = 0; index < SOURCES_HOOK_ACCOUNTS_MAX; index++) {
        sources_setup_audit_fuzz_hooks.book.accounts[index].product = 1U;
        sources_setup_audit_fuzz_hooks.book.accounts[index].used = 1U;
        sources_setup_audit_fuzz_hooks.book.accounts[index].account_hash[0] = (uint8_t)(index + 1U);
        sources_setup_audit_fuzz_hooks.book.accounts[index].account_hash[1] = 2U;
    }
    sources_setup_audit_fuzz_hooks.book.account_count = SOURCES_HOOK_ACCOUNTS_MAX;
    (void)evtest_kit_preset(&bench->kit, "sources.hooks_in", &sources_setup_audit_fuzz_hooks.book,
                            sizeof sources_setup_audit_fuzz_hooks.book);
    (void)sources_setup_bench_call(bench, &call);
}

static void sources_setup_audit_fuzz_cap_telegram(sources_setup_bench *bench) {
    sources_setup_call_spec call = {.caller = CALL_CALLER_PERSON, .person = 1U, .tool = 4U,
                                    .args_json = sources_setup_audit_fuzz_telegram_args};
    memset(&sources_setup_audit_fuzz_telegram, 0, sizeof sources_setup_audit_fuzz_telegram);
    for (uint32_t index = 0; index < SOURCES_ALLOW_CAP; index++) {
        sources_setup_audit_fuzz_telegram.poll.allow[index][0] = (uint8_t)(index + 1U);
        sources_setup_audit_fuzz_telegram.poll.allow[index][1] = 2U;
    }
    sources_setup_audit_fuzz_telegram.poll.allow_count = SOURCES_ALLOW_CAP;
    (void)evtest_kit_preset(&bench->kit, "sources.telegram_in", &sources_setup_audit_fuzz_telegram.poll,
                            sizeof sources_setup_audit_fuzz_telegram.poll);
    (void)sources_setup_bench_call(bench, &call);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    size_t pos = 0;
    uint8_t mode = sources_setup_fuzz_take(data, size, &pos) % 9U;
    if (!sources_setup_bench_open(&sources_setup_fuzz_b)) return 0;
    (void)sources_setup_bench_seed_owner(&sources_setup_fuzz_b, "owner-src@example.invalid");
    (void)sources_setup_bench_add_person(&sources_setup_fuzz_b, 1, "Owner", "owner-src@example.invalid");
    (void)sources_setup_bench_add_person(&sources_setup_fuzz_b, 2, "Staff", "staff-src@example.invalid");
    if (mode == 0U) sources_setup_audit_fuzz_normal(&sources_setup_fuzz_b, data, size, &pos);
    else if (mode == 1U) sources_setup_audit_fuzz_raw(&sources_setup_fuzz_b, data, size, &pos);
    else if (mode == 2U) sources_setup_audit_fuzz_people(&sources_setup_fuzz_b, data, size, &pos);
    else if (mode == 3U) sources_setup_audit_fuzz_owners(&sources_setup_fuzz_b, data, size, &pos);
    else if (mode == 4U) sources_setup_audit_fuzz_audit(&sources_setup_fuzz_b, data, size, &pos);
    else if (mode == 5U) sources_setup_audit_fuzz_config(&sources_setup_fuzz_b, data, size, &pos);
    else if (mode == 6U) sources_setup_audit_fuzz_cap_submit(&sources_setup_fuzz_b);
    else if (mode == 7U) sources_setup_audit_fuzz_cap_hooks(&sources_setup_fuzz_b);
    else sources_setup_audit_fuzz_cap_telegram(&sources_setup_fuzz_b);
    return 0;
}
