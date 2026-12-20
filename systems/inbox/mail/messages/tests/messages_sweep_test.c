#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/mail/messages/tests/messages_bench.h"

static const uint64_t ONE_DAY_SEC = 86400;
static mail_removal_item removal_queue[40];

static void t_open_sweep_at_boundary_second(ctest_t *test) {
    mail_receive_message req = messages_bench_make_receive(1, 1, 1, 1);
    uint8_t msg_id[16];
    uint8_t zero_hash[32] = {0};
    mail_message_removed fact;
    CHECK(test, messages_bench_open());
    CHECK(test, messages_bench_id_for(&req, msg_id));
    CHECK(test, messages_bench_receive(&req));
    messages_bench_advance_seconds(30U * ONE_DAY_SEC - 1U);
    CHECK(test, messages_bench_tick());
    CHECK_EQ_U64(test, messages_bench_outputs(), 0);
    CHECK_EQ_U64(test, mail_messages_blob_fate(messages_bench_book(), req.text_hash), 1);
    messages_bench_advance_seconds(1U);
    CHECK(test, messages_bench_tick());
    CHECK_EQ_U64(test, messages_bench_outputs(), 1);
    CHECK_EQ_U64(test, messages_bench_output_kind(0), MAIL_MESSAGE_REMOVED);
    memcpy(&fact, messages_bench_output_payload(0), sizeof fact);
    CHECK_EQ_MEM(test, fact.message_id, 16, msg_id, 16);
    CHECK_EQ_MEM(test, fact.blob_hash, 32, req.text_hash, 32);
    CHECK_EQ_U64(test, fact.reason, 1);
    const mail_message_slot *slot = mail_messages_find(messages_bench_book(), msg_id);
    CHECK_EQ_U64(test, slot->state, 5);
    CHECK_EQ_MEM(test, slot->text_hash, 32, zero_hash, 32);
    CHECK_EQ_U64(test, mail_messages_blob_fate(messages_bench_book(), req.text_hash), 2);
}

static void t_closed_retention_uses_earlier_deadline(ctest_t *test) {
    mail_receive_message req = messages_bench_make_receive(2, 2, 2, 2);
    uint8_t msg_id[16];
    mail_message_removed fact;
    CHECK(test, messages_bench_open());
    CHECK(test, messages_bench_id_for(&req, msg_id));
    CHECK(test, messages_bench_receive(&req));
    messages_bench_advance_seconds(ONE_DAY_SEC);
    CHECK(test, messages_bench_mark(MAIL_MARK_ANSWERED, msg_id, 10));
    messages_bench_advance_seconds(7U * ONE_DAY_SEC - 1U);
    CHECK(test, messages_bench_tick());
    CHECK_EQ_U64(test, messages_bench_outputs(), 0);
    messages_bench_advance_seconds(1U);
    CHECK(test, messages_bench_tick());
    CHECK_EQ_U64(test, messages_bench_outputs(), 1);
    memcpy(&fact, messages_bench_output_payload(0), sizeof fact);
    CHECK_EQ_U64(test, fact.reason, 2);
}

static void t_per_channel_retention_and_bounds(ctest_t *test) {
    mail_receive_message req = messages_bench_make_receive(5, 3, 3, 3);
    uint8_t msg_id[16];
    CHECK(test, messages_bench_open());
    CHECK(test, messages_bench_set_retention(5, 2, 1));
    CHECK_EQ_U64(test, messages_bench_output_kind(0), MAIL_RETENTION_SET);
    CHECK(test, messages_bench_id_for(&req, msg_id));
    CHECK(test, messages_bench_receive(&req));
    messages_bench_advance_seconds(2U * ONE_DAY_SEC - 1U);
    CHECK(test, messages_bench_tick());
    CHECK_EQ_U64(test, messages_bench_outputs(), 0);
    messages_bench_advance_seconds(1U);
    CHECK(test, messages_bench_tick());
    CHECK_EQ_U64(test, messages_bench_outputs(), 1);
    CHECK_EQ_U64(test, mail_messages_find(messages_bench_book(), msg_id)->state, 5);
}

static void t_sweep_caps_at_32_per_tick_and_shared_blob_stays_live(ctest_t *test) {
    CHECK(test, messages_bench_open());
    for (uint32_t number = 1; number <= 40; number++) {
        mail_receive_message req = messages_bench_make_receive(1, number, number, 777);
        CHECK(test, messages_bench_receive(&req));
    }
    uint8_t shared_hash[32];
    messages_bench_hash(shared_hash, 0xB0, 777);
    messages_bench_advance_seconds(30U * ONE_DAY_SEC);
    CHECK_EQ_U64(test, mail_messages_removal_queue(messages_bench_book(), messages_bench_now_sec(), removal_queue, 40), 40);
    CHECK(test, messages_bench_tick());
    CHECK_EQ_U64(test, messages_bench_outputs(), 32);
    CHECK_EQ_U64(test, mail_messages_blob_fate(messages_bench_book(), shared_hash), 1);
    CHECK(test, messages_bench_tick());
    CHECK_EQ_U64(test, messages_bench_outputs(), 8);
    CHECK_EQ_U64(test, mail_messages_blob_fate(messages_bench_book(), shared_hash), 2);
}

static void t_blob_fate_unknown_present_removed_and_shared(ctest_t *test) {
    mail_receive_message first = messages_bench_make_receive(1, 61, 61, 900);
    mail_receive_message second = messages_bench_make_receive(1, 62, 62, 900);
    uint8_t never_seen[32];
    uint8_t first_id[16];
    CHECK(test, messages_bench_open());
    messages_bench_hash(never_seen, 0xCC, 999);
    CHECK_EQ_U64(test, mail_messages_blob_fate(messages_bench_book(), never_seen), 0);
    CHECK(test, messages_bench_id_for(&first, first_id));
    CHECK(test, messages_bench_receive(&first));
    CHECK(test, messages_bench_receive(&second));
    CHECK_EQ_U64(test, mail_messages_blob_fate(messages_bench_book(), first.text_hash), 1);
    CHECK(test, messages_bench_mark(MAIL_MARK_ANSWERED, first_id, 7));
    messages_bench_advance_seconds(7U * ONE_DAY_SEC);
    CHECK(test, messages_bench_tick());
    CHECK_EQ_U64(test, mail_messages_blob_fate(messages_bench_book(), first.text_hash), 1);
    messages_bench_advance_seconds(23U * ONE_DAY_SEC);
    CHECK(test, messages_bench_tick());
    CHECK_EQ_U64(test, mail_messages_blob_fate(messages_bench_book(), first.text_hash), 2);
    CHECK_EQ_U64(test, mail_messages_blob_fate(messages_bench_book(), never_seen), 0);
}

static void t_restart_refold_removes_nothing_twice_and_blocks_resurrection(ctest_t *test) {
    mail_receive_message req = messages_bench_make_receive(1, 50, 50, 50);
    uint8_t msg_id[16];
    CHECK(test, messages_bench_open());
    CHECK(test, messages_bench_id_for(&req, msg_id));
    CHECK(test, messages_bench_receive(&req));
    messages_bench_advance_seconds(30U * ONE_DAY_SEC);
    CHECK(test, messages_bench_tick());
    CHECK_EQ_U64(test, messages_bench_outputs(), 1);
    messages_state *state = messages_bench_state_mut();
    memset(state, 0, sizeof *state);
    CHECK(test, messages_bench_refold());
    CHECK_EQ_U64(test, mail_messages_find(messages_bench_book(), msg_id)->state, 5);
    CHECK_EQ_U64(test, mail_messages_blob_fate(messages_bench_book(), req.text_hash), 2);
    CHECK(test, messages_bench_tick());
    CHECK_EQ_U64(test, messages_bench_outputs(), 0);
    CHECK(test, messages_bench_receive(&req));
    CHECK_EQ_U64(test, messages_bench_outputs(), 0);
    CHECK(test, messages_bench_mark(MAIL_MARK_SEEN, msg_id, 1));
    CHECK_EQ_U64(test, messages_bench_output_kind(0), MAIL_REJECTED);
}

CTEST_SUITE("messages_sweep",
            {"open_sweep_at_boundary_second", t_open_sweep_at_boundary_second},
            {"closed_retention_uses_earlier_deadline", t_closed_retention_uses_earlier_deadline},
            {"per_channel_retention_and_bounds", t_per_channel_retention_and_bounds},
            {"sweep_caps_at_32_per_tick_and_shared_blob_stays_live",
             t_sweep_caps_at_32_per_tick_and_shared_blob_stays_live},
            {"blob_fate_unknown_present_removed_and_shared",
             t_blob_fate_unknown_present_removed_and_shared},
            {"restart_refold_removes_nothing_twice_and_blocks_resurrection",
             t_restart_refold_removes_nothing_twice_and_blocks_resurrection})
