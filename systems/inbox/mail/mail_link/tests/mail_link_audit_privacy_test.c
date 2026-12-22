#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/mail/mail_link/tests/mail_link_bench.h"

static mail_link_bench mail_link_audit_privacy_bench;
static char mail_link_audit_privacy_reply[512];
static char mail_link_audit_privacy_json[512];

static bool mail_link_audit_privacy_contains(const unsigned char *bytes, size_t length, const char *needle) {
    size_t needle_len = strlen(needle);
    if (needle_len == 0U || needle_len > length) return false;
    for (size_t index = 0; index + needle_len <= length; index++) {
        if (memcmp(bytes + index, needle, needle_len) == 0) return true;
    }
    return false;
}

static void mail_link_audit_privacy_expect_absent(ctest_t *test, const char *needle) {
    const mail_link_audit_book *audit = mail_link_bench_audit();
    uint32_t count = evtest_output_count(&mail_link_audit_privacy_bench.kit.bench);
    CHECK(test, !mail_link_audit_privacy_contains((const unsigned char *)audit, sizeof *audit, needle));
    for (uint32_t index = 0; index < count; index++) {
        ev_head head;
        const unsigned char *payload = NULL;
        CHECK(test, evtest_output(&mail_link_audit_privacy_bench.kit.bench, index, &head, &payload));
        CHECK(test, payload != NULL || head.len == 0U);
        if (payload != NULL) CHECK(test, !mail_link_audit_privacy_contains(payload, head.len, needle));
    }
}

static bool mail_link_audit_privacy_seed(uint8_t thread_id[MAIL_ID_BYTES]) {
    mail_link_msg_spec msg = {.channel = 1, .msg_tag = 0x11, .thread_tag = 0x21, .out_thread = thread_id};
    if (!mail_link_bench_open(&mail_link_audit_privacy_bench)) return false;
    if (!mail_link_bench_seed_owner(&mail_link_audit_privacy_bench, "owner-fake@example.invalid")) return false;
    if (!mail_link_bench_add_person(&mail_link_audit_privacy_bench, 1, "Owner Name Marker",
                                    "owner-fake@example.invalid")) return false;
    if (!mail_link_bench_add_person(&mail_link_audit_privacy_bench, 2, "Secret Name Marker",
                                    "secret-email-marker@example.invalid")) return false;
    return mail_link_bench_receive(&mail_link_audit_privacy_bench, &msg);
}

static void mail_link_audit_privacy_no_name_text_or_reason_in_events(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    char hex[33];
    mail_link_call_spec link_spec = {.caller = 1U, .person = 1U, .tool = 17U,
                                     .args_json = mail_link_audit_privacy_json};
    mail_link_call_spec unlink_spec = {.caller = 1U, .person = 1U, .tool = 18U,
                                       .args_json = mail_link_audit_privacy_json};
    call_reply fixed;
    CHECK(test, mail_link_audit_privacy_seed(thread_id));
    mail_link_bench_hex(thread_id, MAIL_ID_BYTES, hex);
    snprintf(mail_link_audit_privacy_json, sizeof mail_link_audit_privacy_json,
             "{\"thread_id\":\"%s\",\"person_id\":2,\"reason\":\"secret reason marker\","
             "\"confirm\":\"link thread %s to person 2\"}", hex, hex);
    CHECK(test, mail_link_bench_call(&mail_link_audit_privacy_bench, &link_spec));
    CHECK(test, mail_link_bench_last_reply(&fixed, mail_link_audit_privacy_reply,
                                           sizeof mail_link_audit_privacy_reply));
    mail_link_audit_privacy_expect_absent(test, "Secret Name Marker");
    mail_link_audit_privacy_expect_absent(test, "secret-email-marker@example.invalid");
    mail_link_audit_privacy_expect_absent(test, "secret reason marker");
    mail_link_audit_privacy_expect_absent(test, "message text marker");
    snprintf(mail_link_audit_privacy_json, sizeof mail_link_audit_privacy_json,
             "{\"thread_id\":\"%s\",\"confirm\":\"unlink thread %s\"}", hex, hex);
    CHECK(test, mail_link_bench_call(&mail_link_audit_privacy_bench, &unlink_spec));
    mail_link_audit_privacy_expect_absent(test, "Secret Name Marker");
    mail_link_audit_privacy_expect_absent(test, "secret-email-marker@example.invalid");
    mail_link_audit_privacy_expect_absent(test, "secret reason marker");
}

CTEST_SUITE("mail_link_audit_privacy",
            {"no_name_text_or_reason_in_events",
             mail_link_audit_privacy_no_name_text_or_reason_in_events})
