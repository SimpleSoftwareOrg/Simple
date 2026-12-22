#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/mail/mail_link/tests/mail_link_bench.h"

static mail_link_bench mail_link_audit_confirm_link_bench;
static char mail_link_audit_confirm_link_reply[512];
static char mail_link_audit_confirm_link_json[512];
static char mail_link_audit_confirm_link_hex[33];
static uint8_t mail_link_audit_confirm_link_thread[MAIL_ID_BYTES];

static const char *const mail_link_audit_confirm_link_wrong =
    "Refused: confirm must match 'link thread <thread_id> to person <person_id>'.\n";

static bool mail_link_audit_confirm_link_seed(uint8_t thread_id[MAIL_ID_BYTES]) {
    mail_link_msg_spec msg = {.channel = 1, .msg_tag = 0x11, .thread_tag = 0x21, .out_thread = thread_id};
    if (!mail_link_bench_open(&mail_link_audit_confirm_link_bench)) return false;
    if (!mail_link_bench_seed_owner(&mail_link_audit_confirm_link_bench, "owner-fake@example.invalid")) return false;
    if (!mail_link_bench_add_person(&mail_link_audit_confirm_link_bench, 1, "Owner One",
                                    "owner-fake@example.invalid")) return false;
    if (!mail_link_bench_add_person(&mail_link_audit_confirm_link_bench, 2, "Guest Two",
                                    "guest-fake@example.invalid")) return false;
    if (!mail_link_bench_add_person(&mail_link_audit_confirm_link_bench, 3, "Guest Three",
                                    "three-fake@example.invalid")) return false;
    if (!mail_link_bench_receive(&mail_link_audit_confirm_link_bench, &msg)) return false;
    memcpy(mail_link_audit_confirm_link_thread, thread_id, MAIL_ID_BYTES);
    mail_link_bench_hex(thread_id, MAIL_ID_BYTES, mail_link_audit_confirm_link_hex);
    return true;
}

static void mail_link_audit_confirm_link_expect(ctest_t *test, const char *args) {
    mail_link_call_spec spec = {.caller = 1U, .person = 1U, .tool = 17U, .args_json = args};
    call_reply fixed;
    mail_link_viewed viewed;
    CHECK(test, mail_link_bench_call(&mail_link_audit_confirm_link_bench, &spec));
    CHECK(test, mail_link_bench_last_reply(&fixed, mail_link_audit_confirm_link_reply,
                                           sizeof mail_link_audit_confirm_link_reply));
    CHECK_EQ_U64(test, fixed.is_error, 1);
    CHECK_EQ_STR(test, mail_link_audit_confirm_link_reply, mail_link_audit_confirm_link_wrong);
    CHECK(test, mail_link_bench_last_viewed(&viewed));
    CHECK_EQ_U64(test, viewed.action, 1);
    CHECK_EQ_U64(test, viewed.outcome, 4);
    CHECK_EQ_U64(test, mail_link_bench_linked_count(), 0);
    CHECK_EQ_U64(test, mail_link_bench_unlinked_count(), 0);
    CHECK_EQ_U64(test, mail_messages_thread_person(mail_link_bench_messages(),
                                                   mail_link_audit_confirm_link_thread), 0);
    CHECK_EQ_U64(test, mail_link_audit_held(mail_link_bench_audit(), false), 0);
}

static void mail_link_audit_confirm_link_refuses_missing_confirm(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    CHECK(test, mail_link_audit_confirm_link_seed(thread_id));
    snprintf(mail_link_audit_confirm_link_json, sizeof mail_link_audit_confirm_link_json,
             "{\"thread_id\":\"%s\",\"person_id\":2,\"reason\":\"ok\"}",
             mail_link_audit_confirm_link_hex);
    mail_link_audit_confirm_link_expect(test, mail_link_audit_confirm_link_json);
}

static void mail_link_audit_confirm_link_refuses_wrong_type_confirm(ctest_t *test) {
    static const char *const values[] = {"7", "true", "null", "[]", "{}"};
    uint8_t thread_id[MAIL_ID_BYTES];
    CHECK(test, mail_link_audit_confirm_link_seed(thread_id));
    for (size_t index = 0; index < sizeof values / sizeof values[0]; index++) {
        snprintf(mail_link_audit_confirm_link_json, sizeof mail_link_audit_confirm_link_json,
                 "{\"thread_id\":\"%s\",\"person_id\":2,\"reason\":\"ok\",\"confirm\":%s}",
                 mail_link_audit_confirm_link_hex, values[index]);
        mail_link_audit_confirm_link_expect(test, mail_link_audit_confirm_link_json);
    }
}

static void mail_link_audit_confirm_link_refuses_case_difference(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    CHECK(test, mail_link_audit_confirm_link_seed(thread_id));
    snprintf(mail_link_audit_confirm_link_json, sizeof mail_link_audit_confirm_link_json,
             "{\"thread_id\":\"%s\",\"person_id\":2,\"reason\":\"ok\","
             "\"confirm\":\"Link thread %s to person 2\"}",
             mail_link_audit_confirm_link_hex, mail_link_audit_confirm_link_hex);
    mail_link_audit_confirm_link_expect(test, mail_link_audit_confirm_link_json);
}

static void mail_link_audit_confirm_link_refuses_one_char_difference(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    CHECK(test, mail_link_audit_confirm_link_seed(thread_id));
    snprintf(mail_link_audit_confirm_link_json, sizeof mail_link_audit_confirm_link_json,
             "{\"thread_id\":\"%s\",\"person_id\":2,\"reason\":\"ok\","
             "\"confirm\":\"link threqd %s to person 2\"}",
             mail_link_audit_confirm_link_hex, mail_link_audit_confirm_link_hex);
    mail_link_audit_confirm_link_expect(test, mail_link_audit_confirm_link_json);
}

static void mail_link_audit_confirm_link_refuses_trailing_space(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    CHECK(test, mail_link_audit_confirm_link_seed(thread_id));
    snprintf(mail_link_audit_confirm_link_json, sizeof mail_link_audit_confirm_link_json,
             "{\"thread_id\":\"%s\",\"person_id\":2,\"reason\":\"ok\","
             "\"confirm\":\"link thread %s to person 2 \"}",
             mail_link_audit_confirm_link_hex, mail_link_audit_confirm_link_hex);
    mail_link_audit_confirm_link_expect(test, mail_link_audit_confirm_link_json);
}

static void mail_link_audit_confirm_link_refuses_other_thread(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    uint8_t other_thread[MAIL_ID_BYTES];
    char other_hex[33];
    mail_link_msg_spec other_msg = {.channel = 1, .msg_tag = 0x12, .thread_tag = 0x22,
                                    .out_thread = other_thread};
    CHECK(test, mail_link_audit_confirm_link_seed(thread_id));
    CHECK(test, mail_link_bench_receive(&mail_link_audit_confirm_link_bench, &other_msg));
    mail_link_bench_hex(other_thread, MAIL_ID_BYTES, other_hex);
    snprintf(mail_link_audit_confirm_link_json, sizeof mail_link_audit_confirm_link_json,
             "{\"thread_id\":\"%s\",\"person_id\":2,\"reason\":\"ok\","
             "\"confirm\":\"link thread %s to person 2\"}",
             mail_link_audit_confirm_link_hex, other_hex);
    mail_link_audit_confirm_link_expect(test, mail_link_audit_confirm_link_json);
    CHECK_EQ_U64(test, mail_messages_thread_person(mail_link_bench_messages(), other_thread), 0);
}

static void mail_link_audit_confirm_link_refuses_other_person(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    CHECK(test, mail_link_audit_confirm_link_seed(thread_id));
    snprintf(mail_link_audit_confirm_link_json, sizeof mail_link_audit_confirm_link_json,
             "{\"thread_id\":\"%s\",\"person_id\":2,\"reason\":\"ok\","
             "\"confirm\":\"link thread %s to person 3\"}",
             mail_link_audit_confirm_link_hex, mail_link_audit_confirm_link_hex);
    mail_link_audit_confirm_link_expect(test, mail_link_audit_confirm_link_json);
}

static void mail_link_audit_confirm_link_refuses_before_missing_thread(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    CHECK(test, mail_link_audit_confirm_link_seed(thread_id));
    snprintf(mail_link_audit_confirm_link_json, sizeof mail_link_audit_confirm_link_json,
             "{\"thread_id\":\"%s\",\"person_id\":2,\"reason\":\"ok\","
             "\"confirm\":\"link thread %s to person 3\"}",
             "0123456789abcdef0123456789abcdef", "0123456789abcdef0123456789abcdef");
    mail_link_audit_confirm_link_expect(test, mail_link_audit_confirm_link_json);
    snprintf(mail_link_audit_confirm_link_json, sizeof mail_link_audit_confirm_link_json,
             "{\"thread_id\":\"0123456789abcdef0123456789abcdef\",\"person_id\":2,"
             "\"reason\":\"ok\",\"confirm\":\"Link thread 0123456789abcdef0123456789abcdef to person 2\"}");
    mail_link_audit_confirm_link_expect(test, mail_link_audit_confirm_link_json);
}

CTEST_SUITE("mail_link_audit_confirm_link",
            {"refuses_missing_confirm", mail_link_audit_confirm_link_refuses_missing_confirm},
            {"refuses_wrong_type_confirm", mail_link_audit_confirm_link_refuses_wrong_type_confirm},
            {"refuses_case_difference", mail_link_audit_confirm_link_refuses_case_difference},
            {"refuses_one_char_difference", mail_link_audit_confirm_link_refuses_one_char_difference},
            {"refuses_trailing_space", mail_link_audit_confirm_link_refuses_trailing_space},
            {"refuses_other_thread", mail_link_audit_confirm_link_refuses_other_thread},
            {"refuses_other_person", mail_link_audit_confirm_link_refuses_other_person},
            {"refuses_before_missing_thread", mail_link_audit_confirm_link_refuses_before_missing_thread})
