#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/inbox/mail/inbox_view/tests/inbox_view_bench.h"

static inbox_view_bench inbox_view_fuzz_bench;

static uint8_t inbox_view_fuzz_take(const uint8_t *data, size_t size, size_t *pos) {
    if (*pos >= size) return 0U;
    uint8_t byte = data[*pos];
    *pos += 1U;
    return byte;
}

static void inbox_view_fuzz_seed_access(const uint8_t *data, size_t size, size_t *pos) {
    mail_access_set grant;
    mail_thread_erased erased;
    memset(&grant, 0, sizeof grant);
    grant.person = (uint32_t)(inbox_view_fuzz_take(data, size, pos) % 4U) + 1U;
    grant.enabled = inbox_view_fuzz_take(data, size, pos) & 1U;
    memset(grant.thread_id, inbox_view_fuzz_take(data, size, pos), MAIL_ID_BYTES);
    (void)inbox_view_bench_step(&inbox_view_fuzz_bench, MAIL_ACCESS_SET, &grant, sizeof grant);
    memset(&erased, 0, sizeof erased);
    erased.person = 1U;
    erased.erased_utc = 1769940000;
    memset(erased.thread_id, inbox_view_fuzz_take(data, size, pos), MAIL_ID_BYTES);
    (void)inbox_view_bench_step(&inbox_view_fuzz_bench, MAIL_THREAD_ERASED, &erased, sizeof erased);
}

static void inbox_view_fuzz_seed_audit(const uint8_t *data, size_t size, size_t *pos) {
    uint8_t count = (uint8_t)(inbox_view_fuzz_take(data, size, pos) % 4U);
    for (uint8_t index = 0; index < count; index++) {
        mail_inbox_viewed viewed;
        memset(&viewed, 0, sizeof viewed);
        viewed.person = inbox_view_fuzz_take(data, size, pos) % 4U;
        viewed.action = inbox_view_fuzz_take(data, size, pos) % 12U;
        viewed.outcome = (uint8_t)((inbox_view_fuzz_take(data, size, pos) % 4U) + 1U);
        viewed.caller = (uint8_t)((inbox_view_fuzz_take(data, size, pos) % 3U) + 1U);
        memset(viewed.thread_id, inbox_view_fuzz_take(data, size, pos), MAIL_ID_BYTES);
        (void)inbox_view_bench_step(&inbox_view_fuzz_bench, MAIL_INBOX_VIEWED, &viewed, sizeof viewed);
    }
}

static void inbox_view_fuzz_run_answer(const uint8_t *data, size_t size, size_t *pos) {
    mail_inbox_answered ans;
    memset(&ans, 0, sizeof ans);
    ans.call = (call_request){.ticket = {.conn = 1, .person = inbox_view_fuzz_take(data, size, pos) % 4U,
                                         .tool = inbox_view_fuzz_take(data, size, pos) % 12U,
                                         .caller = (uint8_t)((inbox_view_fuzz_take(data, size, pos) % 3U) + 1U)},
                              .starts = 1, .address = {.system = 8, .slot = 1}};
    ans.action = inbox_view_fuzz_take(data, size, pos) % 12U;
    ans.outcome = (uint8_t)((inbox_view_fuzz_take(data, size, pos) % 8U) + 1U);
    ans.reply_reason = inbox_view_fuzz_take(data, size, pos) % 18U;
    ans.offset = (uint32_t)(inbox_view_fuzz_take(data, size, pos) % 2049U);
    ans.audit_show = inbox_view_fuzz_take(data, size, pos) % 3U;
    ans.audit_filter_action = inbox_view_fuzz_take(data, size, pos) % 12U;
    ans.audit_filter_flags = inbox_view_fuzz_take(data, size, pos) & 7U;
    memset(ans.thread_id, inbox_view_fuzz_take(data, size, pos), MAIL_ID_BYTES);
    (void)inbox_view_bench_step(&inbox_view_fuzz_bench, MAIL_INBOX_ANSWERED, &ans, sizeof ans);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    size_t pos = 0;
    if (!inbox_view_bench_open(&inbox_view_fuzz_bench)) return 0;
    (void)inbox_view_bench_seed_owner(&inbox_view_fuzz_bench, "owner-fake@example.invalid");
    (void)inbox_view_bench_add_person(&inbox_view_fuzz_bench, 1, "Owner", "owner-fake@example.invalid");
    (void)inbox_view_bench_add_person(&inbox_view_fuzz_bench, 2, "Staff", "staff-fake@example.invalid");
    (void)inbox_view_bench_receive_msg(&inbox_view_fuzz_bench, 1, inbox_view_fuzz_take(data, size, &pos) | 1U, 12);
    inbox_view_fuzz_seed_access(data, size, &pos);
    inbox_view_fuzz_seed_audit(data, size, &pos);
    inbox_view_fuzz_run_answer(data, size, &pos);
    return 0;
}
