#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/foreign/inbox_foreign.h"
#include "systems/inbox/mail/mail_link/mail_link.h"
#include "systems/inbox/system/inbox_system.h"
#include "systems/inbox/system/tests/inbox_bench.h"

static inbox_bench sys_link_bench;
static evwire_report sys_link_report;
static char sys_link_args[512];
static char sys_link_reply[1024];
static char sys_link_body[512];

static bool inbox_link_sys_mail(uint8_t caller, uint32_t person, uint16_t tool, const char *args) {
    inbox_bench_mail_req req = {.caller = caller, .person = person, .tool = tool, .args_json = args};
    return inbox_bench_mail_call(&sys_link_bench, &req);
}

static bool inbox_link_sys_open(void) {
    static const inbox_bench_hook_account accts[] = {{.product = 1, .account_id = "acct_sys_link"}};
    static const inbox_bench_hook_cfg cfg = {
        .dm_window_s = 3600, .comment_window_s = 86400, .accounts = accts, .count = 1};
    if (!inbox_bench_open(&sys_link_bench, EVWIRE_STRICT, &sys_link_report)) return false;
    if (!inbox_bench_start(&sys_link_bench)) return false;
    if (!inbox_bench_set_hook_settings(&sys_link_bench, &cfg)) return false;
    if (!inbox_bench_seed_owner(&sys_link_bench, "owner-lnk@example.invalid")) return false;
    if (!inbox_bench_add_person(&sys_link_bench, 1, "Owner Link", "owner-lnk@example.invalid")) return false;
    if (!inbox_bench_add_person(&sys_link_bench, 2, "Jordan Example", "jordan-lnk@example.invalid")) return false;
    if (!inbox_bench_add_person(&sys_link_bench, 3, "Resp Link", "resp-lnk@example.invalid")) return false;
    return inbox_bench_enable_sources(&sys_link_bench);
}

static int64_t inbox_link_sys_now_s(void) {
    ports_wall_time_t now = {0};
    (void)simclock_wall_now(&sys_link_bench.clock, &now);
    return now.sec;
}

static bool inbox_link_sys_deliver_dm(const char *mid, const char *sender, const char *text) {
    inbox_bench_hook_spec spec = {.body = sys_link_body, .product = 1, .store_blob = 1};
    int64_t now_s = inbox_link_sys_now_s();
    snprintf(sys_link_body, sizeof sys_link_body,
             "{\"object\":\"page\",\"entry\":[{\"id\":\"acct_sys_link\",\"time\":%lld,"
             "\"messaging\":[{\"sender\":{\"id\":\"%s\"},\"recipient\":{\"id\":\"acct_sys_link\"},"
             "\"timestamp\":%lld,\"message\":{\"mid\":\"%s\",\"text\":\"%s\"}}]}]}",
             (long long)now_s, sender, (long long)now_s * 1000LL, mid, text);
    return inbox_bench_deliver_hook(&sys_link_bench, &spec);
}

static void inbox_link_sys_reply_check(ctest_t *test, uint32_t person, uint16_t tool, const char *args) {
    call_reply fixed;
    CHECK(test, inbox_link_sys_mail(1, person, tool, args));
    CHECK(test, inbox_bench_last_call_reply(&sys_link_bench, &fixed, sys_link_reply, sizeof sys_link_reply));
}

static bool inbox_link_bytes_lack(const uint8_t *hay, uint32_t hay_len, const char *needle) {
    size_t need = strlen(needle);
    if (need == 0U || hay_len < need) return true;
    for (uint32_t pos = 0; pos + need <= hay_len; pos++) {
        if (memcmp(hay + pos, needle, need) == 0) return false;
    }
    return true;
}

static bool inbox_link_is_meta_kind(uint16_t kind) {
    return kind == MAIL_THREAD_LINKED || kind == MAIL_THREAD_UNLINKED ||
           kind == MAIL_LINK_VIEWED || kind == MAIL_CALL_REPLY;
}

static bool inbox_link_facts_lack(const inbox_bench *bench, const char *forbidden) {
    uint32_t offset = 0;
    rawfile_record rec;
    while (offset < bench->area.used &&
           rawfile_parse(bench->area.bytes + offset, bench->area.used - offset, offset, &rec)) {
        if (inbox_link_is_meta_kind(rec.head.kind) &&
            !inbox_link_bytes_lack(rec.payload, rec.head.len, forbidden)) {
            return false;
        }
        offset += rec.size;
    }
    return true;
}

static void inbox_link_check_no_leaks(ctest_t *test) {
    CHECK(test, inbox_link_facts_lack(&sys_link_bench, "owner verified id"));
    CHECK(test, inbox_link_facts_lack(&sys_link_bench, "plain guest text"));
    CHECK(test, inbox_link_facts_lack(&sys_link_bench, "Jordan Example"));
    CHECK(test, inbox_link_facts_lack(&sys_link_bench, "jordan-lnk@example.invalid"));
}

static void t_sys_link_unlink_visible_in_get_and_waiting_flag_only(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    char hex[33];
    CHECK(test, inbox_link_sys_open());
    CHECK(test, inbox_link_sys_deliver_dm("mid_lnk_1", "guest_lnk_1", "plain guest text"));
    memcpy(thread_id, inbox_bench_mail(&sys_link_bench)->messages[0].thread_id, MAIL_ID_BYTES);
    inbox_bench_hex(thread_id, MAIL_ID_BYTES, hex);
    inbox_link_sys_reply_check(test, 1, 0, "{}");
    CHECK(test, strstr(sys_link_reply, " | linked=no\n") != NULL);
    snprintf(sys_link_args, sizeof sys_link_args,
             "{\"thread_id\":\"%s\",\"person_id\":2,\"reason\":\"owner verified id\","
             "\"confirm\":\"link thread %s to person 2\"}", hex, hex);
    inbox_link_sys_reply_check(test, 1, 17, sys_link_args);
    CHECK(test, strstr(sys_link_reply, "\"linked\":true") != NULL);
    CHECK_EQ_U64(test, mail_messages_thread_person(inbox_bench_mail(&sys_link_bench), thread_id), 2);
    inbox_link_check_no_leaks(test);
    inbox_link_sys_reply_check(test, 1, 0, "{}");
    CHECK(test, strstr(sys_link_reply, " | linked=yes\n") != NULL);
    CHECK(test, strstr(sys_link_reply, "person_id=") == NULL);
    snprintf(sys_link_args, sizeof sys_link_args, "{\"thread_id\":\"%s\"}", hex);
    inbox_link_sys_reply_check(test, 1, 1, sys_link_args);
    CHECK(test, strstr(sys_link_reply, " | person_id=2 | ") != NULL);
    snprintf(sys_link_args, sizeof sys_link_args,
             "{\"thread_id\":\"%s\",\"confirm\":\"unlink thread %s\"}", hex, hex);
    inbox_link_sys_reply_check(test, 1, 18, sys_link_args);
    CHECK_EQ_U64(test, mail_messages_thread_person(inbox_bench_mail(&sys_link_bench), thread_id), 0);
}

static void t_sys_granted_responder_refused_and_audited(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    char hex[33];
    uint32_t before_audit;
    CHECK(test, inbox_link_sys_open());
    CHECK(test, inbox_link_sys_deliver_dm("mid_lnk_2", "guest_lnk_2", "hello responder test"));
    memcpy(thread_id, inbox_bench_mail(&sys_link_bench)->messages[0].thread_id, MAIL_ID_BYTES);
    CHECK(test, inbox_bench_grant(&sys_link_bench, 3, thread_id, 1));
    inbox_bench_hex(thread_id, MAIL_ID_BYTES, hex);
    before_audit = inbox_bench_count_log_kind(&sys_link_bench, MAIL_LINK_VIEWED);
    snprintf(sys_link_args, sizeof sys_link_args,
             "{\"thread_id\":\"%s\",\"person_id\":2,\"reason\":\"try link\","
             "\"confirm\":\"link thread %s to person 2\"}", hex, hex);
    inbox_link_sys_reply_check(test, 3, 17, sys_link_args);
    CHECK_EQ_STR(test, sys_link_reply, "Refused: owner access is required.\n");
    CHECK_EQ_U64(test, mail_messages_thread_person(inbox_bench_mail(&sys_link_bench), thread_id), 0);
    CHECK_EQ_U64(test, inbox_bench_count_log_kind(&sys_link_bench, MAIL_LINK_VIEWED), before_audit + 1U);
    snprintf(sys_link_args, sizeof sys_link_args,
             "{\"thread_id\":\"%s\",\"confirm\":\"unlink thread %s\"}", hex, hex);
    inbox_link_sys_reply_check(test, 3, 18, sys_link_args);
    CHECK_EQ_STR(test, sys_link_reply, "Refused: owner access is required.\n");
    CHECK_EQ_U64(test, inbox_bench_count_log_kind(&sys_link_bench, MAIL_LINK_VIEWED), before_audit + 2U);
}

static void t_sys_erase_and_person_removal_clear_link(ctest_t *test) {
    uint8_t thread_one[MAIL_ID_BYTES];
    uint8_t thread_two[MAIL_ID_BYTES];
    char hex_one[33];
    char hex_two[33];
    CHECK(test, inbox_link_sys_open());
    CHECK(test, inbox_link_sys_deliver_dm("mid_lnk_3", "guest_lnk_3", "first clear test"));
    CHECK(test, inbox_link_sys_deliver_dm("mid_lnk_4", "guest_lnk_4", "second clear test"));
    memcpy(thread_one, inbox_bench_mail(&sys_link_bench)->messages[0].thread_id, MAIL_ID_BYTES);
    memcpy(thread_two, inbox_bench_mail(&sys_link_bench)->messages[1].thread_id, MAIL_ID_BYTES);
    inbox_bench_hex(thread_one, MAIL_ID_BYTES, hex_one);
    inbox_bench_hex(thread_two, MAIL_ID_BYTES, hex_two);
    snprintf(sys_link_args, sizeof sys_link_args,
             "{\"thread_id\":\"%s\",\"person_id\":2,\"reason\":\"check\","
             "\"confirm\":\"link thread %s to person 2\"}", hex_one, hex_one);
    inbox_link_sys_reply_check(test, 1, 17, sys_link_args);
    snprintf(sys_link_args, sizeof sys_link_args,
             "{\"thread_id\":\"%s\",\"person_id\":2,\"reason\":\"check\","
             "\"confirm\":\"link thread %s to person 2\"}", hex_two, hex_two);
    inbox_link_sys_reply_check(test, 1, 17, sys_link_args);
    CHECK_EQ_U64(test, mail_messages_thread_person(inbox_bench_mail(&sys_link_bench), thread_one), 2);
    CHECK_EQ_U64(test, mail_messages_thread_person(inbox_bench_mail(&sys_link_bench), thread_two), 2);
    snprintf(sys_link_args, sizeof sys_link_args,
             "{\"thread_id\":\"%s\",\"confirm\":\"erase thread %s\"}", hex_one, hex_one);
    inbox_link_sys_reply_check(test, 1, 16, sys_link_args);
    CHECK_EQ_U64(test, mail_messages_thread_person(inbox_bench_mail(&sys_link_bench), thread_one), 0);
    CHECK_EQ_U64(test, mail_messages_thread_person(inbox_bench_mail(&sys_link_bench), thread_two), 2);
    CHECK(test, inbox_bench_remove_person(&sys_link_bench, 2));
    CHECK_EQ_U64(test, mail_messages_thread_person(inbox_bench_mail(&sys_link_bench), thread_two), 0);
}

static void t_sys_message_with_person_identifiers_stays_unlinked(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    CHECK(test, inbox_link_sys_open());
    CHECK(test, inbox_link_sys_deliver_dm("mid_lnk_5", "jordan-lnk@example.invalid",
                                          "Jordan Example jordan-lnk@example.invalid 00005551234"));
    memcpy(thread_id, inbox_bench_mail(&sys_link_bench)->messages[0].thread_id, MAIL_ID_BYTES);
    CHECK_EQ_U64(test, mail_messages_thread_person(inbox_bench_mail(&sys_link_bench), thread_id), 0);
    CHECK_EQ_U64(test, inbox_bench_count_log_kind(&sys_link_bench, MAIL_THREAD_LINKED), 0);
}

static void inbox_link_check_module_emits(ctest_t *test, const ev_module *mod,
                                          uint32_t *link_emitters) {
    for (uint16_t hidx = 0; hidx < mod->handler_count; hidx++) {
        const ev_handler *handler = &mod->handlers[hidx];
        for (uint16_t eidx = 0; eidx < handler->emit_count; eidx++) {
            uint16_t kind = handler->emits[eidx].kind;
            if (kind != MAIL_THREAD_LINKED && kind != MAIL_THREAD_UNLINKED) continue;
            CHECK(test, mod == &mail_link_module);
            *link_emitters += 1U;
        }
    }
}

static void inbox_link_check_module_folds(ctest_t *test, const ev_module *mod,
                                          uint32_t *link_folders) {
    for (uint16_t sidx = 0; sidx < mod->selector_count; sidx++) {
        const ev_selector *sel = &mod->selectors[sidx];
        for (uint16_t fidx = 0; fidx < sel->fold_count; fidx++) {
            uint16_t kind = sel->folds[fidx].kind;
            if (kind != MAIL_THREAD_LINKED && kind != MAIL_THREAD_UNLINKED) continue;
            CHECK_EQ_STR(test, sel->name, "mail.messages");
            *link_folders += 1U;
        }
    }
}

static void t_sys_only_mail_link_emits_and_folds_link_entries(ctest_t *test) {
    uint32_t link_emitters = 0;
    uint32_t link_folders = 0;
    for (uint16_t sub = 0; sub < inbox_system.subsystem_count; sub++) {
        const ev_subsystem *subsystem = &inbox_system.subsystems[sub];
        for (uint16_t idx = 0; idx < subsystem->instance_count; idx++) {
            const ev_module *mod = subsystem->instances[idx].module;
            inbox_link_check_module_emits(test, mod, &link_emitters);
            inbox_link_check_module_folds(test, mod, &link_folders);
        }
    }
    CHECK_EQ_U64(test, link_emitters, 2);
    CHECK_EQ_U64(test, link_folders, 2);
}

static void inbox_link_check_bad_confirm(ctest_t *test, const uint8_t thread_id[MAIL_ID_BYTES], const char *want) {
    char hex[33];
    inbox_bench_hex(thread_id, MAIL_ID_BYTES, hex);
    snprintf(sys_link_args, sizeof sys_link_args,
             "{\"thread_id\":\"%s\",\"person_id\":2,\"reason\":\"check\",\"confirm\":\"bad\"}", hex);
    inbox_link_sys_reply_check(test, 1, 17, sys_link_args);
    CHECK_EQ_STR(test, sys_link_reply, want);
}

static void t_sys_confirm_wrong_no_oracle_for_missing_expired_erased(ctest_t *test) {
    uint8_t thread_live[MAIL_ID_BYTES];
    uint8_t thread_erased[MAIL_ID_BYTES];
    uint8_t thread_expired[MAIL_ID_BYTES];
    uint8_t thread_miss[MAIL_ID_BYTES];
    const char *want = "Refused: confirm must match 'link thread <thread_id> to person <person_id>'.\n";
    memset(thread_miss, 0x88, sizeof thread_miss);
    CHECK(test, inbox_link_sys_open());
    CHECK(test, inbox_link_sys_deliver_dm("mid_lnk_8", "guest_lnk_8", "oracle check expired"));
    memcpy(thread_expired, inbox_bench_mail(&sys_link_bench)->messages[0].thread_id, MAIL_ID_BYTES);
    CHECK(test, inbox_bench_tick(&sys_link_bench, 31U * 86400U));
    CHECK(test, inbox_link_sys_deliver_dm("mid_lnk_6", "guest_lnk_6", "oracle check live"));
    CHECK(test, inbox_link_sys_deliver_dm("mid_lnk_7", "guest_lnk_7", "oracle check erased"));
    memcpy(thread_live, inbox_bench_mail(&sys_link_bench)->messages[1].thread_id, MAIL_ID_BYTES);
    memcpy(thread_erased, inbox_bench_mail(&sys_link_bench)->messages[2].thread_id, MAIL_ID_BYTES);
    CHECK(test, inbox_bench_erase_thread(&sys_link_bench, 1, thread_erased));
    inbox_link_check_bad_confirm(test, thread_live, want);
    inbox_link_check_bad_confirm(test, thread_expired, want);
    inbox_link_check_bad_confirm(test, thread_erased, want);
    inbox_link_check_bad_confirm(test, thread_miss, want);
}

CTEST_SUITE("inbox_link_system",
            {"sys_link_unlink_visible_in_get_and_waiting_flag_only",
             t_sys_link_unlink_visible_in_get_and_waiting_flag_only},
            {"sys_granted_responder_refused_and_audited", t_sys_granted_responder_refused_and_audited},
            {"sys_erase_and_person_removal_clear_link", t_sys_erase_and_person_removal_clear_link},
            {"sys_message_with_person_identifiers_stays_unlinked",
             t_sys_message_with_person_identifiers_stays_unlinked},
            {"sys_only_mail_link_emits_and_folds_link_entries",
             t_sys_only_mail_link_emits_and_folds_link_entries},
            {"sys_confirm_wrong_no_oracle_for_missing_expired_erased",
             t_sys_confirm_wrong_no_oracle_for_missing_expired_erased})
