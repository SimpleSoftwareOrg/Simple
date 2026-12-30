#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/call/call.h"
#include "lib/mod/declare/declare.h"
#include "lib/mod/outcall/outcall.h"
#include "systems/inbox/foreign/inbox_foreign.h"
#include "systems/inbox/mail/catalog/mail_catalog.h"
#include "systems/inbox/mail/inbox_ask/inbox_ask.h"
#include "systems/inbox/mail/inbox_setup/inbox_setup.h"
#include "systems/inbox/mail/inbox_view/inbox_view.h"
#include "systems/inbox/mail/mail_actor/mail_actor.h"
#include "systems/inbox/mail/mail_bridge/mail_bridge.h"
#include "systems/inbox/mail/mail_link/mail_link.h"
#include "systems/inbox/mail/messages/messages.h"
#include "systems/inbox/mail/replies/replies.h"
#include "systems/inbox/mail/waiting_summary/waiting_summary.h"
#include "systems/inbox/sources/catalog/sources_catalog.h"
#include "systems/inbox/sources/hooks_in/hooks_in.h"
#include "systems/inbox/sources/hooks_send/hooks_send.h"
#include "systems/inbox/sources/reviews_in/reviews_in.h"
#include "systems/inbox/sources/reviews_send/reviews_send.h"
#include "systems/inbox/sources/sources_setup/sources_setup.h"
#include "systems/inbox/sources/submit_ask/submit_ask.h"
#include "systems/inbox/sources/telegram_in/telegram_in.h"
#include "systems/inbox/sources/telegram_send/telegram_send.h"
#include "systems/inbox/system/inbox_system.h"
#include "systems/inbox/system/tests/inbox_bench.h"

static inbox_bench sys_bench;
static evwire_report sys_report;

static void check_sources_initial(ctest_t *test) {
    const outcall_state *initial = inbox_system.subsystems[1].instances[3].initial;
    const declare_state *declared = inbox_system.subsystems[1].instances[6].initial;
    CHECK(test, initial != NULL);
    CHECK_EQ_U64(test, initial->blobs.system, 8);
    CHECK(test, declared != NULL);
    CHECK(test, declared->table.tools == sources_submit_rows);
    CHECK_EQ_U64(test, declared->table.tool_count, 6);
    CHECK_EQ_U64(test, declared->progress.own.system, 8);
    CHECK_EQ_U64(test, declared->progress.own.slot, 2);
}

static void check_sources_tail_instances(ctest_t *test) {
    CHECK(test, inbox_system.subsystems[1].instances[5].module == &sources_setup_module);
    CHECK(test, inbox_system.subsystems[1].instances[6].module == &declare_module);
    CHECK(test, inbox_system.subsystems[1].instances[7].module == &call_8_module);
    CHECK(test, inbox_system.subsystems[1].instances[8].module == &telegram_send_module);
    CHECK(test, inbox_system.subsystems[1].instances[9].module == &reviews_send_module);
    CHECK(test, inbox_system.subsystems[1].instances[10].module == &hooks_send_module);
}

static void check_sources_instances(ctest_t *test) {
    CHECK_EQ_STR(test, inbox_system.subsystems[1].name, "sources");
    CHECK(test, inbox_system.subsystems[1].catalog == &sources_catalog);
    CHECK_EQ_U64(test, inbox_system.subsystems[1].instance_count, 11);
    CHECK(test, inbox_system.subsystems[1].instances[0].module == &telegram_in_module);
    CHECK(test, inbox_system.subsystems[1].instances[1].module == &reviews_in_module);
    CHECK(test, inbox_system.subsystems[1].instances[2].module == &hooks_in_module);
    CHECK(test, inbox_system.subsystems[1].instances[3].module == &outcall_module);
    CHECK(test, inbox_system.subsystems[1].instances[4].module == &submit_ask_module);
    check_sources_tail_instances(test);
    check_sources_initial(test);
}

static void check_mail_initial(ctest_t *test) {
    const declare_state *mail_decl = inbox_system.subsystems[0].instances[5].initial;
    CHECK(test, mail_decl != NULL);
    CHECK(test, mail_decl->table.tools == mail_inbox_rows);
    CHECK_EQ_U64(test, mail_decl->table.tool_count, 19);
}

static void check_mail_tail_instances(ctest_t *test) {
    CHECK(test, inbox_system.subsystems[0].instances[5].module == &declare_module);
    CHECK(test, inbox_system.subsystems[0].instances[6].module == &call_8_module);
    CHECK(test, inbox_system.subsystems[0].instances[7].module == &mail_actor_module);
    CHECK(test, inbox_system.subsystems[0].instances[8].module == &mail_link_module);
    CHECK(test, inbox_system.subsystems[0].instances[9].module == &mail_bridge_module);
    CHECK(test, inbox_system.subsystems[0].instances[10].module == &waiting_summary_module);
}

static void check_mail_instances(ctest_t *test) {
    CHECK_EQ_STR(test, inbox_system.subsystems[0].name, "mail");
    CHECK(test, inbox_system.subsystems[0].catalog == &mail_catalog);
    CHECK_EQ_U64(test, inbox_system.subsystems[0].instance_count, 11);
    CHECK(test, inbox_system.subsystems[0].instances[0].module == &messages_module);
    CHECK(test, inbox_system.subsystems[0].instances[1].module == &replies_module);
    CHECK(test, inbox_system.subsystems[0].instances[2].module == &inbox_view_module);
    CHECK(test, inbox_system.subsystems[0].instances[3].module == &inbox_ask_module);
    CHECK(test, inbox_system.subsystems[0].instances[4].module == &inbox_setup_module);
    check_mail_tail_instances(test);
    check_mail_initial(test);
}

static void check_subsystems_and_instances(ctest_t *test) {
    CHECK_EQ_STR(test, inbox_system.name, "inbox");
    CHECK_EQ_U64(test, INBOX_SYSTEM_NUMBER, 8);
    CHECK_EQ_U64(test, inbox_system.subsystem_count, 2);
    check_mail_instances(test);
    check_sources_instances(test);
}

static void check_sources_silent_flags(ctest_t *test) {
    const telegram_in_state *telegram = inbox_system.subsystems[1].instances[0].initial;
    const reviews_in_state *reviews = inbox_system.subsystems[1].instances[1].initial;
    const hooks_in_state *hooks = inbox_system.subsystems[1].instances[2].initial;
    CHECK(test, telegram != NULL && telegram->poll.disabled == 1);
    CHECK(test, reviews != NULL && reviews->poll.tick_seen == 2);
    CHECK(test, hooks != NULL && hooks->book.disabled == 1);
}

static void check_sources_silent_setup(ctest_t *test) {
    const sources_setup_state *setup = inbox_system.subsystems[1].instances[5].initial;
    CHECK(test, setup != NULL && setup->config.disabled[0] == 1 && setup->config.disabled[1] == 1);
    CHECK(test, setup != NULL && setup->config.disabled[2] == 1 && setup->config.disabled[3] == 1);
}

static void t_sources_start_silent(ctest_t *test) {
    check_sources_silent_flags(test);
    check_sources_silent_setup(test);
}

static void t_inbox_system_declaration_and_budgets_pinned(ctest_t *test) {
    check_subsystems_and_instances(test);
    CHECK(test, inbox_system.foreign == &inbox_foreign);
    CHECK_EQ_U64(test, inbox_system.shared_count, 0);
    CHECK_EQ_U64(test, inbox_system.input_count, 39);
    CHECK_EQ_U64(test, inbox_system.outlet_count, 25);
    CHECK_EQ_U64(test, inbox_system.outlets[23].kind, MAIL_WAITING_SUMMARY);
    CHECK(test, inbox_system.outlets[23].entry == &mail_waiting_summary_entry);
    CHECK_EQ_U64(test, inbox_system.outlets[24].kind, MAIL_WAITING_FOR_POSTING);
    CHECK(test, inbox_system.outlets[24].entry == &mail_waiting_for_posting_entry);
    CHECK_EQ_U64(test, inbox_system.step_bytes, 4194304);
    CHECK_EQ_U64(test, inbox_system.inbox_bytes, 196608);
    CHECK_EQ_U64(test, inbox_system.inbox_inputs, 8);
    CHECK_EQ_U64(test, INBOX_SCRATCH_BYTES, 266240);
}

static void t_message_ready_and_mail_receive_layout_match(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(sources_message_ready), 136);
    CHECK_EQ_U64(test, sizeof(mail_receive_message), 136);
    CHECK_EQ_U64(test, offsetof(sources_message_ready, ext_id_hash),
                 offsetof(mail_receive_message, ext_id_hash));
    CHECK_EQ_U64(test, offsetof(sources_message_ready, thread_key_hash),
                 offsetof(mail_receive_message, thread_key_hash));
    CHECK_EQ_U64(test, offsetof(sources_message_ready, text_hash),
                 offsetof(mail_receive_message, text_hash));
    CHECK_EQ_U64(test, offsetof(sources_message_ready, sender_hash),
                 offsetof(mail_receive_message, sender_hash));
    CHECK_EQ_U64(test, offsetof(sources_message_ready, text_bytes),
                 offsetof(mail_receive_message, text_bytes));
    CHECK_EQ_U64(test, offsetof(sources_message_ready, channel),
                 offsetof(mail_receive_message, channel));
    CHECK_EQ_U64(test, offsetof(sources_message_ready, reserved),
                 offsetof(mail_receive_message, reserved));
}

static void t_message_window_and_mail_receive_window_layout_match(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(sources_message_window), 48);
    CHECK_EQ_U64(test, sizeof(mail_receive_window), 48);
    CHECK_EQ_U64(test, offsetof(sources_message_window, ext_id_hash),
                 offsetof(mail_receive_window, ext_id_hash));
    CHECK_EQ_U64(test, offsetof(sources_message_window, window_closes_utc),
                 offsetof(mail_receive_window, window_closes_utc));
    CHECK_EQ_U64(test, offsetof(sources_message_window, channel),
                 offsetof(mail_receive_window, channel));
    CHECK_EQ_U64(test, offsetof(sources_message_window, reserved),
                 offsetof(mail_receive_window, reserved));
}

static void t_actor_bridge_layouts_match(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(sources_recipient_blob), 104);
    CHECK_EQ_U64(test, sizeof(mail_recipient_blob), 104);
    CHECK_EQ_U64(test, sizeof(mail_send_wanted), 160);
    CHECK_EQ_U64(test, sizeof(sources_send_wanted), 160);
    CHECK_EQ_U64(test, sizeof(sources_send_ended), 64);
    CHECK_EQ_U64(test, sizeof(mail_send_ended), 64);
    CHECK_EQ_U64(test, sizeof(mail_send_cancel), 24);
    CHECK_EQ_U64(test, sizeof(sources_send_cancel), 24);
    CHECK_EQ_U64(test, sizeof(mail_send_wanted_page), 168);
    CHECK_EQ_U64(test, sizeof(sources_send_wanted_page), 168);
    CHECK_EQ_U64(test, offsetof(mail_send_wanted_page, window_closes_utc), 136);
    CHECK_EQ_U64(test, offsetof(sources_send_wanted_page, window_closes_utc), 136);
}

static void check_mail_selectors(ctest_t *test) {
    CHECK(test, evplan_selector_named(&sys_bench.plan, 0, "mail.messages") != EVPLAN_NONE);
    CHECK(test, evplan_selector_named(&sys_bench.plan, 0, "mail.replies") != EVPLAN_NONE);
    CHECK(test, evplan_selector_named(&sys_bench.plan, 0, "mail.actor") != EVPLAN_NONE);
    CHECK(test, evplan_selector_named(&sys_bench.plan, 0, "mail.link_audit") != EVPLAN_NONE);
    CHECK(test, evplan_selector_named(&sys_bench.plan, 0, "mail.inbox_roles") != EVPLAN_NONE);
    CHECK(test, evplan_selector_named(&sys_bench.plan, 0, "mail.inbox_access") != EVPLAN_NONE);
    CHECK(test, evplan_selector_named(&sys_bench.plan, 0, "mail.inbox_audit") != EVPLAN_NONE);
}

static void check_inbox_selectors_present(ctest_t *test) {
    check_mail_selectors(test);
    CHECK(test, evplan_selector_named(&sys_bench.plan, 0, "sources.telegram_in") != EVPLAN_NONE);
    CHECK(test, evplan_selector_named(&sys_bench.plan, 0, "sources.telegram_send") != EVPLAN_NONE);
    CHECK(test, evplan_selector_named(&sys_bench.plan, 0, "sources.reviews_in") != EVPLAN_NONE);
    CHECK(test, evplan_selector_named(&sys_bench.plan, 0, "sources.reviews_send") != EVPLAN_NONE);
    CHECK(test, evplan_selector_named(&sys_bench.plan, 0, "sources.hooks_in") != EVPLAN_NONE);
    CHECK(test, evplan_selector_named(&sys_bench.plan, 0, "sources.hooks_send") != EVPLAN_NONE);
    CHECK(test, evplan_selector_named(&sys_bench.plan, 0, "sources.submit_ask") != EVPLAN_NONE);
    CHECK(test, evplan_selector_named(&sys_bench.plan, 0, "outcall.calls") != EVPLAN_NONE);
    CHECK(test, evplan_selector_named(&sys_bench.plan, 0, "outcall.blobs") != EVPLAN_NONE);
}

static void t_inbox_plan_builds_in_both_modes(ctest_t *test) {
    CHECK(test, inbox_bench_open(&sys_bench, EVWIRE_BENCH, &sys_report));
    CHECK(test, sys_bench.plan.built);
    CHECK(test, inbox_bench_open(&sys_bench, EVWIRE_STRICT, &sys_report));
    CHECK_EQ_STR(test, evwire_finding_name(sys_report.finding), "ok");
    CHECK(test, sys_bench.plan.built);
    check_inbox_selectors_present(test);
}

static void t_inbox_blob_fate_tracks_unknown_hash(ctest_t *test) {
    uint8_t absent_hash[MAIL_HASH_BYTES];
    memset(absent_hash, 0x42, sizeof absent_hash);
    CHECK(test, inbox_bench_open(&sys_bench, EVWIRE_STRICT, &sys_report));
    CHECK_EQ_U64(test, inbox_blob_fate(&inbox_system, absent_hash), 0);
}

CTEST_SUITE("inbox_system",
            {"sources_start_silent", t_sources_start_silent},
            {"inbox_system_declaration_and_budgets_pinned", t_inbox_system_declaration_and_budgets_pinned},
            {"message_ready_and_mail_receive_layout_match", t_message_ready_and_mail_receive_layout_match},
            {"message_window_and_mail_receive_window_layout_match",
             t_message_window_and_mail_receive_window_layout_match},
            {"actor_bridge_layouts_match", t_actor_bridge_layouts_match},
            {"inbox_plan_builds_in_both_modes", t_inbox_plan_builds_in_both_modes},
            {"inbox_blob_fate_tracks_unknown_hash", t_inbox_blob_fate_tracks_unknown_hash})
