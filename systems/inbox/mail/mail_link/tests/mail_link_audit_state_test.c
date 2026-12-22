#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/mail/mail_link/tests/mail_link_bench.h"

static mail_link_bench mail_link_audit_state_bench;
static char mail_link_audit_state_reply[512];
static char mail_link_audit_state_json[512];

static bool mail_link_audit_state_seed(uint8_t thread_id[MAIL_ID_BYTES]) {
    mail_link_msg_spec msg = {.channel = 1, .msg_tag = 0x11, .thread_tag = 0x21, .out_thread = thread_id};
    if (!mail_link_bench_open(&mail_link_audit_state_bench)) return false;
    if (!mail_link_bench_seed_owner(&mail_link_audit_state_bench, "owner-fake@example.invalid")) return false;
    if (!mail_link_bench_add_person(&mail_link_audit_state_bench, 1, "Owner One", "owner-fake@example.invalid")) {
        return false;
    }
    if (!mail_link_bench_add_person(&mail_link_audit_state_bench, 2, "Guest Two", "guest-two@example.invalid")) {
        return false;
    }
    if (!mail_link_bench_add_person(&mail_link_audit_state_bench, 3, "Guest Three", "guest-three@example.invalid")) {
        return false;
    }
    if (!mail_link_bench_add_person(&mail_link_audit_state_bench, 4, "Gone Four", "gone-four@example.invalid")) {
        return false;
    }
    if (!mail_link_bench_remove_person(&mail_link_audit_state_bench, 4)) return false;
    return mail_link_bench_receive(&mail_link_audit_state_bench, &msg);
}

static void mail_link_audit_state_link_args(const uint8_t thread_id[MAIL_ID_BYTES], uint32_t person_id,
                                            char *out) {
    char hex[33];
    mail_link_bench_hex(thread_id, MAIL_ID_BYTES, hex);
    snprintf(out, 512, "{\"thread_id\":\"%s\",\"person_id\":%u,\"reason\":\"ok\","
                       "\"confirm\":\"link thread %s to person %u\"}", hex, person_id, hex, person_id);
}

static void mail_link_audit_state_unlink_args(const uint8_t thread_id[MAIL_ID_BYTES], char *out) {
    char hex[33];
    mail_link_bench_hex(thread_id, MAIL_ID_BYTES, hex);
    snprintf(out, 512, "{\"thread_id\":\"%s\",\"confirm\":\"unlink thread %s\"}", hex, hex);
}

static bool mail_link_audit_state_link_person(const uint8_t thread_id[MAIL_ID_BYTES], uint32_t person_id) {
    mail_link_call_spec spec = {.caller = 1U, .person = 1U, .tool = 17U,
                                .args_json = mail_link_audit_state_json};
    mail_link_audit_state_link_args(thread_id, person_id, mail_link_audit_state_json);
    return mail_link_bench_call(&mail_link_audit_state_bench, &spec);
}

static void mail_link_audit_state_expect_link_error(ctest_t *test, const char *args, const char *want,
                                                    uint64_t outcome) {
    mail_link_call_spec spec = {.caller = 1U, .person = 1U, .tool = 17U, .args_json = args};
    call_reply fixed;
    mail_link_viewed viewed;
    CHECK(test, mail_link_bench_call(&mail_link_audit_state_bench, &spec));
    CHECK(test, mail_link_bench_last_reply(&fixed, mail_link_audit_state_reply,
                                           sizeof mail_link_audit_state_reply));
    CHECK_EQ_U64(test, fixed.is_error, 1);
    CHECK_EQ_STR(test, mail_link_audit_state_reply, want);
    CHECK(test, mail_link_bench_last_viewed(&viewed));
    CHECK_EQ_U64(test, viewed.action, 1);
    CHECK_EQ_U64(test, viewed.outcome, outcome);
    CHECK_EQ_U64(test, mail_link_bench_linked_count(), 0);
    CHECK_EQ_U64(test, mail_link_bench_unlinked_count(), 0);
}

static void mail_link_audit_state_expect_unlink_error(ctest_t *test, const char *args, const char *want,
                                                      uint64_t outcome) {
    mail_link_call_spec spec = {.caller = 1U, .person = 1U, .tool = 18U, .args_json = args};
    call_reply fixed;
    mail_link_viewed viewed;
    CHECK(test, mail_link_bench_call(&mail_link_audit_state_bench, &spec));
    CHECK(test, mail_link_bench_last_reply(&fixed, mail_link_audit_state_reply,
                                           sizeof mail_link_audit_state_reply));
    CHECK_EQ_U64(test, fixed.is_error, 1);
    CHECK_EQ_STR(test, mail_link_audit_state_reply, want);
    CHECK(test, mail_link_bench_last_viewed(&viewed));
    CHECK_EQ_U64(test, viewed.action, 2);
    CHECK_EQ_U64(test, viewed.outcome, outcome);
    CHECK_EQ_U64(test, mail_link_bench_linked_count(), 0);
    CHECK_EQ_U64(test, mail_link_bench_unlinked_count(), 0);
}

static bool mail_link_audit_state_expire(uint8_t msg_tag, uint8_t thread_tag) {
    uint8_t ext_hash[MAIL_HASH_BYTES];
    uint8_t thread_hash[MAIL_HASH_BYTES];
    uint8_t message_id[MAIL_ID_BYTES];
    mail_message_removed removed;
    memset(ext_hash, msg_tag, sizeof ext_hash);
    memset(thread_hash, thread_tag, sizeof thread_hash);
    if (!mail_messages_derive_id(1U, ext_hash, thread_hash, message_id)) return false;
    memset(&removed, 0, sizeof removed);
    memcpy(removed.message_id, message_id, MAIL_ID_BYTES);
    memset(removed.blob_hash, (uint8_t)(msg_tag ^ 0x5AU), MAIL_HASH_BYTES);
    removed.removed_utc = mail_link_audit_state_bench.time_us / 1000000LL;
    removed.channel = 1U;
    removed.reason = 1U;
    return mail_link_bench_fold_raw(&mail_link_audit_state_bench, MAIL_MESSAGE_REMOVED, &removed, sizeof removed);
}

static void mail_link_audit_state_refuses_link_unknown_person(ctest_t *test) {
    static const uint32_t people[] = {5U, 99U, 129U};
    uint8_t thread_id[MAIL_ID_BYTES];
    CHECK(test, mail_link_audit_state_seed(thread_id));
    for (size_t index = 0; index < sizeof people / sizeof people[0]; index++) {
        mail_link_audit_state_link_args(thread_id, people[index], mail_link_audit_state_json);
        mail_link_audit_state_expect_link_error(test, mail_link_audit_state_json,
                                                "Refused: person is unknown or removed.\n", 2U);
        CHECK_EQ_U64(test, mail_messages_thread_person(mail_link_bench_messages(), thread_id), 0);
    }
}

static void mail_link_audit_state_refuses_link_removed_person(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    CHECK(test, mail_link_audit_state_seed(thread_id));
    mail_link_audit_state_link_args(thread_id, 4U, mail_link_audit_state_json);
    mail_link_audit_state_expect_link_error(test, mail_link_audit_state_json,
                                            "Refused: person is unknown or removed.\n", 2U);
    CHECK_EQ_U64(test, mail_messages_thread_person(mail_link_bench_messages(), thread_id), 0);
}

static void mail_link_audit_state_refuses_link_missing_thread(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    uint8_t missing_thread[MAIL_ID_BYTES];
    memset(missing_thread, 0x77, sizeof missing_thread);
    CHECK(test, mail_link_audit_state_seed(thread_id));
    mail_link_audit_state_link_args(missing_thread, 2U, mail_link_audit_state_json);
    mail_link_audit_state_expect_link_error(test, mail_link_audit_state_json,
                                            "Not found: no such thread.\n", 3U);
    CHECK_EQ_U64(test, mail_messages_thread_person(mail_link_bench_messages(), missing_thread), 0);
    CHECK_EQ_U64(test, mail_messages_thread_person(mail_link_bench_messages(), thread_id), 0);
}

static void mail_link_audit_state_link_after_erase_thread_not_found(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    CHECK(test, mail_link_audit_state_seed(thread_id));
    CHECK(test, mail_link_bench_erase(&mail_link_audit_state_bench, 1U, thread_id));
    mail_link_audit_state_link_args(thread_id, 2U, mail_link_audit_state_json);
    mail_link_audit_state_expect_link_error(test, mail_link_audit_state_json,
                                            "Not found: no such thread.\n", 3U);
    CHECK_EQ_U64(test, mail_messages_thread_person(mail_link_bench_messages(), thread_id), 0);
}

static void mail_link_audit_state_refuses_link_expired_thread(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    CHECK(test, mail_link_audit_state_seed(thread_id));
    CHECK(test, mail_link_audit_state_expire(0x11U, 0x21U));
    mail_link_audit_state_link_args(thread_id, 2U, mail_link_audit_state_json);
    mail_link_audit_state_expect_link_error(test, mail_link_audit_state_json,
                                            "Not found: no such thread.\n", 3U);
    CHECK_EQ_U64(test, mail_messages_thread_person(mail_link_bench_messages(), thread_id), 0);
}

static void mail_link_audit_state_refuses_link_already_linked(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    CHECK(test, mail_link_audit_state_seed(thread_id));
    CHECK(test, mail_link_audit_state_link_person(thread_id, 2U));
    CHECK_EQ_U64(test, mail_messages_thread_person(mail_link_bench_messages(), thread_id), 2);
    mail_link_audit_state_link_args(thread_id, 3U, mail_link_audit_state_json);
    mail_link_audit_state_expect_link_error(test, mail_link_audit_state_json,
                                            "Refused: thread is already linked to a person.\n", 2U);
    CHECK_EQ_U64(test, mail_messages_thread_person(mail_link_bench_messages(), thread_id), 2);
}

static void mail_link_audit_state_link_after_people_removed_succeeds(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    mail_thread_linked linked;
    call_reply fixed;
    CHECK(test, mail_link_audit_state_seed(thread_id));
    CHECK(test, mail_link_audit_state_link_person(thread_id, 2U));
    CHECK(test, mail_link_bench_remove_person(&mail_link_audit_state_bench, 2U));
    CHECK_EQ_U64(test, mail_messages_thread_person(mail_link_bench_messages(), thread_id), 0);
    CHECK(test, mail_link_audit_state_link_person(thread_id, 3U));
    CHECK(test, mail_link_bench_last_reply(&fixed, mail_link_audit_state_reply,
                                           sizeof mail_link_audit_state_reply));
    CHECK_EQ_U64(test, fixed.is_error, 0);
    CHECK(test, mail_link_bench_last_linked(&linked));
    CHECK_EQ_U64(test, linked.person_id, 3);
    CHECK_EQ_U64(test, mail_messages_thread_person(mail_link_bench_messages(), thread_id), 3);
    CHECK(test, strstr(mail_link_audit_state_reply, "Guest") == NULL);
}

static void mail_link_audit_state_refuses_unlink_missing_thread(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    uint8_t missing_thread[MAIL_ID_BYTES];
    memset(missing_thread, 0x77, sizeof missing_thread);
    CHECK(test, mail_link_audit_state_seed(thread_id));
    mail_link_audit_state_unlink_args(missing_thread, mail_link_audit_state_json);
    mail_link_audit_state_expect_unlink_error(test, mail_link_audit_state_json,
                                              "Not found: no such thread.\n", 3U);
    CHECK_EQ_U64(test, mail_messages_thread_person(mail_link_bench_messages(), missing_thread), 0);
}

static void mail_link_audit_state_refuses_unlink_erased_thread(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    CHECK(test, mail_link_audit_state_seed(thread_id));
    CHECK(test, mail_link_audit_state_link_person(thread_id, 2U));
    CHECK(test, mail_link_bench_erase(&mail_link_audit_state_bench, 1U, thread_id));
    CHECK_EQ_U64(test, mail_messages_thread_person(mail_link_bench_messages(), thread_id), 0);
    mail_link_audit_state_unlink_args(thread_id, mail_link_audit_state_json);
    mail_link_audit_state_expect_unlink_error(test, mail_link_audit_state_json,
                                              "Not found: no such thread.\n", 3U);
    CHECK_EQ_U64(test, mail_messages_thread_person(mail_link_bench_messages(), thread_id), 0);
}

static void mail_link_audit_state_refuses_unlink_expired_thread(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    CHECK(test, mail_link_audit_state_seed(thread_id));
    CHECK(test, mail_link_audit_state_link_person(thread_id, 2U));
    CHECK(test, mail_link_audit_state_expire(0x11U, 0x21U));
    CHECK_EQ_U64(test, mail_messages_thread_person(mail_link_bench_messages(), thread_id), 2);
    mail_link_audit_state_unlink_args(thread_id, mail_link_audit_state_json);
    mail_link_audit_state_expect_unlink_error(test, mail_link_audit_state_json,
                                              "Not found: no such thread.\n", 3U);
    CHECK_EQ_U64(test, mail_messages_thread_person(mail_link_bench_messages(), thread_id), 2);
}

static void mail_link_audit_state_refuses_unlink_unlinked_thread(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    mail_link_call_spec spec = {.caller = 1U, .person = 1U, .tool = 18U,
                                .args_json = mail_link_audit_state_json};
    call_reply fixed;
    mail_link_viewed viewed;
    CHECK(test, mail_link_audit_state_seed(thread_id));
    mail_link_audit_state_unlink_args(thread_id, mail_link_audit_state_json);
    CHECK(test, mail_link_bench_call(&mail_link_audit_state_bench, &spec));
    CHECK(test, mail_link_bench_last_reply(&fixed, mail_link_audit_state_reply,
                                           sizeof mail_link_audit_state_reply));
    CHECK_EQ_U64(test, fixed.is_error, 0);
    CHECK_EQ_STR(test, mail_link_audit_state_reply, "Unchanged: thread is not linked to a person.\n");
    CHECK(test, mail_link_bench_last_viewed(&viewed));
    CHECK_EQ_U64(test, viewed.action, 2);
    CHECK_EQ_U64(test, viewed.outcome, 1);
    CHECK_EQ_U64(test, mail_link_bench_unlinked_count(), 0);
    CHECK_EQ_U64(test, mail_messages_thread_person(mail_link_bench_messages(), thread_id), 0);
}

static void mail_link_audit_state_unlink_linked_thread_succeeds(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    mail_link_call_spec spec = {.caller = 1U, .person = 1U, .tool = 18U,
                                .args_json = mail_link_audit_state_json};
    mail_thread_unlinked unlinked;
    call_reply fixed;
    CHECK(test, mail_link_audit_state_seed(thread_id));
    CHECK(test, mail_link_audit_state_link_person(thread_id, 2U));
    mail_link_audit_state_unlink_args(thread_id, mail_link_audit_state_json);
    CHECK(test, mail_link_bench_call(&mail_link_audit_state_bench, &spec));
    CHECK(test, mail_link_bench_last_reply(&fixed, mail_link_audit_state_reply,
                                           sizeof mail_link_audit_state_reply));
    CHECK_EQ_U64(test, fixed.is_error, 0);
    CHECK(test, mail_link_bench_last_unlinked(&unlinked));
    CHECK_EQ_U64(test, unlinked.person_id, 2);
    CHECK_EQ_U64(test, unlinked.unlinked_by, 1);
    CHECK_EQ_MEM(test, unlinked.thread_id, 16, thread_id, 16);
    CHECK_EQ_U64(test, mail_messages_thread_person(mail_link_bench_messages(), thread_id), 0);
}

CTEST_SUITE("mail_link_audit_state",
            {"refuses_link_unknown_person", mail_link_audit_state_refuses_link_unknown_person},
            {"refuses_link_removed_person", mail_link_audit_state_refuses_link_removed_person},
            {"refuses_link_missing_thread", mail_link_audit_state_refuses_link_missing_thread},
            {"link_after_erase_thread_not_found", mail_link_audit_state_link_after_erase_thread_not_found},
            {"refuses_link_expired_thread", mail_link_audit_state_refuses_link_expired_thread},
            {"refuses_link_already_linked", mail_link_audit_state_refuses_link_already_linked},
            {"link_after_people_removed_succeeds", mail_link_audit_state_link_after_people_removed_succeeds},
            {"refuses_unlink_missing_thread", mail_link_audit_state_refuses_unlink_missing_thread},
            {"refuses_unlink_erased_thread", mail_link_audit_state_refuses_unlink_erased_thread},
            {"refuses_unlink_expired_thread", mail_link_audit_state_refuses_unlink_expired_thread},
            {"refuses_unlink_unlinked_thread", mail_link_audit_state_refuses_unlink_unlinked_thread},
            {"unlink_linked_thread_succeeds", mail_link_audit_state_unlink_linked_thread_succeeds})
