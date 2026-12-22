#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/mail/replies/tests/replies_bench.h"

static mail_replies_book replies_refusal_receive_snapshot;

static void replies_refusal_receive_save(void) {
    memcpy(&replies_refusal_receive_snapshot, replies_bench_book(), sizeof replies_refusal_receive_snapshot);
}

static void replies_refusal_receive_check_ignored(ctest_t *test, uint16_t kind, const void *payload, uint32_t length) {
    uint32_t before = replies_bench_outputs();
    replies_refusal_receive_save();
    CHECK(test, replies_bench_fold_stored(kind, payload, length));
    CHECK_EQ_U64(test, replies_bench_outputs(), before);
    CHECK_EQ_MEM(test, &replies_refusal_receive_snapshot, sizeof replies_refusal_receive_snapshot,
                 replies_bench_book(), sizeof replies_refusal_receive_snapshot);
}

static void replies_refusal_receive_check_layout(ctest_t *test, uint16_t kind, const void *payload, uint32_t length) {
    uint32_t before = replies_bench_outputs();
    replies_refusal_receive_save();
    CHECK(test, !replies_bench_fold_stored(kind, payload, length));
    CHECK_EQ_U64(test, replies_bench_outputs(), before);
    CHECK_EQ_MEM(test, &replies_refusal_receive_snapshot, sizeof replies_refusal_receive_snapshot,
                 replies_bench_book(), sizeof replies_refusal_receive_snapshot);
}

static mail_receive_message replies_refusal_receive_make_message(void) {
    mail_receive_message event;
    memset(&event, 0, sizeof event);
    event.text_bytes = 64;
    event.channel = 1;
    replies_bench_hash(event.ext_id_hash, 0xE2, 1);
    replies_bench_hash(event.thread_key_hash, 0x7B, 1);
    replies_bench_hash(event.text_hash, 0xB1, 1);
    replies_bench_hash(event.sender_hash, 0x5F, 1);
    return event;
}

static mail_receive_window replies_refusal_receive_make_window(void) {
    mail_receive_window window;
    memset(&window, 0, sizeof window);
    replies_bench_hash(window.ext_id_hash, 0xE2, 1);
    window.window_closes_utc = replies_bench_now_sec() + 3600;
    window.channel = 1;
    return window;
}

static mail_answer_window_set replies_refusal_receive_make_setting(void) {
    mail_answer_window_set setting;
    memset(&setting, 0, sizeof setting);
    setting.window_s = 100;
    setting.channel = 1;
    return setting;
}

static void t_replies_refusal_receive_message_wrong_channel_ignored(ctest_t *test) {
    mail_receive_message event = replies_refusal_receive_make_message();
    event.channel = 0;
    CHECK(test, replies_bench_open());
    replies_refusal_receive_check_ignored(test, MAIL_RECEIVE_MESSAGE, &event, sizeof event);
}

static void t_replies_refusal_receive_message_text_bytes_above_max_ignored(ctest_t *test) {
    mail_receive_message event = replies_refusal_receive_make_message();
    event.text_bytes = 1048577;
    CHECK(test, replies_bench_open());
    replies_refusal_receive_check_ignored(test, MAIL_RECEIVE_MESSAGE, &event, sizeof event);
}

static void t_replies_refusal_receive_message_zero_ext_hash_ignored(ctest_t *test) {
    mail_receive_message event = replies_refusal_receive_make_message();
    memset(event.ext_id_hash, 0, sizeof event.ext_id_hash);
    CHECK(test, replies_bench_open());
    replies_refusal_receive_check_ignored(test, MAIL_RECEIVE_MESSAGE, &event, sizeof event);
}

static void t_replies_refusal_receive_message_zero_thread_key_hash_ignored(ctest_t *test) {
    mail_receive_message event = replies_refusal_receive_make_message();
    memset(event.thread_key_hash, 0, sizeof event.thread_key_hash);
    CHECK(test, replies_bench_open());
    replies_refusal_receive_check_ignored(test, MAIL_RECEIVE_MESSAGE, &event, sizeof event);
}

static void t_replies_refusal_receive_message_zero_text_hash_ignored(ctest_t *test) {
    mail_receive_message event = replies_refusal_receive_make_message();
    memset(event.text_hash, 0, sizeof event.text_hash);
    CHECK(test, replies_bench_open());
    replies_refusal_receive_check_ignored(test, MAIL_RECEIVE_MESSAGE, &event, sizeof event);
}

static void t_replies_refusal_receive_message_zero_sender_hash_ignored(ctest_t *test) {
    mail_receive_message event = replies_refusal_receive_make_message();
    memset(event.sender_hash, 0, sizeof event.sender_hash);
    CHECK(test, replies_bench_open());
    replies_refusal_receive_check_ignored(test, MAIL_RECEIVE_MESSAGE, &event, sizeof event);
}

static void t_replies_refusal_receive_message_reserved_nonzero_refused_by_layout(ctest_t *test) {
    mail_receive_message event = replies_refusal_receive_make_message();
    event.reserved[0] = 1;
    CHECK(test, replies_bench_open());
    replies_refusal_receive_check_layout(test, MAIL_RECEIVE_MESSAGE, &event, sizeof event);
}

static void t_replies_refusal_receive_message_derive_failures_unreachable(ctest_t *test) {
    mail_receive_message event = replies_refusal_receive_make_message();
    uint8_t message_id[MAIL_ID_BYTES];
    uint8_t thread_id[MAIL_ID_BYTES];
    CHECK(test, replies_bench_open());
    CHECK(test, mail_reply_derive_msg_id(event.channel, event.ext_id_hash, event.thread_key_hash, message_id));
    CHECK(test, mail_reply_derive_thread_id(event.channel, event.thread_key_hash, thread_id));
    CHECK(test, replies_bench_fold_stored(MAIL_RECEIVE_MESSAGE, &event, sizeof event));
    CHECK_EQ_U64(test, replies_bench_book()->pending_ext.used, 1);
}

static void t_replies_refusal_receive_window_wrong_channel_ignored(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    mail_receive_window window = replies_refusal_receive_make_window();
    window.channel = 0;
    CHECK(test, replies_bench_open());
    CHECK(test, replies_bench_seed_receive(1, 1, 1, thread_id));
    replies_refusal_receive_check_ignored(test, MAIL_RECEIVE_WINDOW, &window, sizeof window);
}

static void t_replies_refusal_receive_window_closes_zero_ignored(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    mail_receive_window window = replies_refusal_receive_make_window();
    window.window_closes_utc = 0;
    CHECK(test, replies_bench_open());
    CHECK(test, replies_bench_seed_receive(1, 1, 1, thread_id));
    replies_refusal_receive_check_ignored(test, MAIL_RECEIVE_WINDOW, &window, sizeof window);
}

static void t_replies_refusal_receive_window_closes_negative_ignored(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    mail_receive_window window = replies_refusal_receive_make_window();
    window.window_closes_utc = -1;
    CHECK(test, replies_bench_open());
    CHECK(test, replies_bench_seed_receive(1, 1, 1, thread_id));
    replies_refusal_receive_check_ignored(test, MAIL_RECEIVE_WINDOW, &window, sizeof window);
}

static void t_replies_refusal_receive_window_zero_ext_hash_ignored(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    mail_receive_window window = replies_refusal_receive_make_window();
    memset(window.ext_id_hash, 0, sizeof window.ext_id_hash);
    CHECK(test, replies_bench_open());
    CHECK(test, replies_bench_seed_receive(1, 1, 1, thread_id));
    replies_refusal_receive_check_ignored(test, MAIL_RECEIVE_WINDOW, &window, sizeof window);
}

static void t_replies_refusal_receive_window_reserved_nonzero_refused_by_layout(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    mail_receive_window window = replies_refusal_receive_make_window();
    window.reserved[0] = 1;
    CHECK(test, replies_bench_open());
    CHECK(test, replies_bench_seed_receive(1, 1, 1, thread_id));
    replies_refusal_receive_check_layout(test, MAIL_RECEIVE_WINDOW, &window, sizeof window);
}

static void t_replies_refusal_receive_window_unknown_thread_ignored(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    mail_receive_window window = replies_refusal_receive_make_window();
    window.channel = 2;
    CHECK(test, replies_bench_open());
    CHECK(test, replies_bench_seed_receive(1, 1, 1, thread_id));
    replies_refusal_receive_check_ignored(test, MAIL_RECEIVE_WINDOW, &window, sizeof window);
}

static void replies_refusal_receive_seed_window(void) {
    mail_answer_window_set setting = replies_refusal_receive_make_setting();
    (void)replies_bench_fold_stored(MAIL_ANSWER_WINDOW_SET, &setting, sizeof setting);
}

static void t_replies_refusal_answer_window_set_wrong_channel_ignored(ctest_t *test) {
    mail_answer_window_set setting = replies_refusal_receive_make_setting();
    setting.channel = 0;
    CHECK(test, replies_bench_open());
    replies_refusal_receive_seed_window();
    replies_refusal_receive_check_ignored(test, MAIL_ANSWER_WINDOW_SET, &setting, sizeof setting);
}

static void t_replies_refusal_answer_window_set_above_max_ignored(ctest_t *test) {
    mail_answer_window_set setting = replies_refusal_receive_make_setting();
    setting.window_s = 31536001;
    CHECK(test, replies_bench_open());
    replies_refusal_receive_seed_window();
    replies_refusal_receive_check_ignored(test, MAIL_ANSWER_WINDOW_SET, &setting, sizeof setting);
}

static void t_replies_refusal_answer_window_set_reserved_nonzero_refused_by_layout(ctest_t *test) {
    mail_answer_window_set setting = replies_refusal_receive_make_setting();
    setting.reserved[0] = 1;
    CHECK(test, replies_bench_open());
    replies_refusal_receive_check_layout(test, MAIL_ANSWER_WINDOW_SET, &setting, sizeof setting);
}

CTEST_SUITE("replies_refusal_receive",
            {"receive_message_wrong_channel_ignored", t_replies_refusal_receive_message_wrong_channel_ignored},
            {"receive_message_text_bytes_above_max_ignored",
             t_replies_refusal_receive_message_text_bytes_above_max_ignored},
            {"receive_message_zero_ext_hash_ignored",
             t_replies_refusal_receive_message_zero_ext_hash_ignored},
            {"receive_message_zero_thread_key_hash_ignored",
             t_replies_refusal_receive_message_zero_thread_key_hash_ignored},
            {"receive_message_zero_text_hash_ignored",
             t_replies_refusal_receive_message_zero_text_hash_ignored},
            {"receive_message_zero_sender_hash_ignored",
             t_replies_refusal_receive_message_zero_sender_hash_ignored},
            {"receive_message_reserved_nonzero_refused_by_layout",
             t_replies_refusal_receive_message_reserved_nonzero_refused_by_layout},
            {"receive_message_derive_failures_unreachable",
             t_replies_refusal_receive_message_derive_failures_unreachable},
            {"receive_window_wrong_channel_ignored", t_replies_refusal_receive_window_wrong_channel_ignored},
            {"receive_window_closes_zero_ignored", t_replies_refusal_receive_window_closes_zero_ignored},
            {"receive_window_closes_negative_ignored", t_replies_refusal_receive_window_closes_negative_ignored},
            {"receive_window_zero_ext_hash_ignored", t_replies_refusal_receive_window_zero_ext_hash_ignored},
            {"receive_window_reserved_nonzero_refused_by_layout",
             t_replies_refusal_receive_window_reserved_nonzero_refused_by_layout},
            {"receive_window_unknown_thread_ignored", t_replies_refusal_receive_window_unknown_thread_ignored},
            {"answer_window_set_wrong_channel_ignored",
             t_replies_refusal_answer_window_set_wrong_channel_ignored},
            {"answer_window_set_above_max_ignored", t_replies_refusal_answer_window_set_above_max_ignored},
            {"answer_window_set_reserved_nonzero_refused_by_layout",
             t_replies_refusal_answer_window_set_reserved_nonzero_refused_by_layout})
