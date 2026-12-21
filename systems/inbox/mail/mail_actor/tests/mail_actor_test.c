#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/mail/mail_actor/tests/mail_actor_bench.h"

static mail_actor_bench mail_actor_test_bench;

static bool mail_actor_seed_tg_recipient(uint8_t tag, const char *chat_text,
                                         uint8_t out_thread[MAIL_ID_BYTES]) {
    if (!mail_actor_bench_seed_thread(&mail_actor_test_bench, 1U, tag, out_thread)) return false;
    return mail_actor_bench_add_recipient(&mail_actor_test_bench, 1U, tag, chat_text);
}

static bool mail_actor_draft_approve(const uint8_t thread_id[MAIL_ID_BYTES], uint8_t author_kind,
                                     uint8_t tag, uint8_t out_reply_id[MAIL_ID_BYTES]) {
    mail_actor_bench_draft spec = {.thread_id = thread_id, .text_bytes = 30U,
                                   .author_kind = author_kind, .tag = tag};
    return mail_actor_bench_draft_and_approve(&mail_actor_test_bench, &spec, out_reply_id);
}

static void t_mail_actor_approved_telegram_emits_send_wanted(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    uint8_t reply_id[MAIL_ID_BYTES];
    mail_actor_bench_draft spec = {.thread_id = thread_id, .text_bytes = 48U,
                                   .author_kind = MAIL_AUTHOR_MODEL, .tag = 1U};
    mail_send_wanted wanted;
    CHECK(test, mail_actor_bench_open(&mail_actor_test_bench));
    CHECK(test, mail_actor_seed_tg_recipient(1U, "55123456789", thread_id));
    CHECK(test, mail_actor_bench_draft_and_approve(&mail_actor_test_bench, &spec, reply_id));
    CHECK_EQ_U64(test, mail_actor_bench_count_kind(&mail_actor_test_bench, MAIL_SEND_WANTED), 1);
    CHECK(test, mail_actor_bench_find_kind(&mail_actor_test_bench, MAIL_SEND_WANTED, &wanted, sizeof wanted));
    CHECK_EQ_U64(test, wanted.send_seq, 1);
    CHECK_EQ_U64(test, wanted.channel, 1);
    CHECK_EQ_U64(test, wanted.disclosure, 1);
    CHECK_EQ_U64(test, wanted.text_bytes, 48);
    CHECK_EQ_U64(test, wanted.recipient_blob_bytes, 11);
    CHECK_EQ_MEM(test, wanted.reply_id, 16, reply_id, 16);
    CHECK(test, mail_actor_flight_for_thread(&mail_actor_test_bench.actor.book, thread_id) != NULL);
    CHECK(test, mail_actor_bench_refold(&mail_actor_test_bench));
}

static void t_mail_actor_approved_reviews_emits_send_wanted(ctest_t *test) {
    static const char review_id[] = "rv-mail-01";
    uint8_t thread_id[MAIL_ID_BYTES];
    uint8_t reply_id[MAIL_ID_BYTES];
    mail_actor_bench_draft spec = {.thread_id = thread_id, .text_bytes = 51U,
                                   .author_kind = MAIL_AUTHOR_PERSON, .tag = 0x0aU};
    mail_send_wanted wanted;
    CHECK(test, mail_actor_bench_open(&mail_actor_test_bench));
    CHECK(test, mail_actor_bench_seed_thread(&mail_actor_test_bench, 2U, 0x0aU, thread_id));
    CHECK(test, mail_actor_bench_add_recipient(&mail_actor_test_bench, 2U, 0x0aU, review_id));
    CHECK(test, mail_actor_bench_draft_and_approve(&mail_actor_test_bench, &spec, reply_id));
    CHECK_EQ_U64(test, mail_actor_bench_count_kind(&mail_actor_test_bench, MAIL_SEND_WANTED_LONG), 1);
    CHECK_EQ_U64(test, mail_actor_bench_count_kind(&mail_actor_test_bench, MAIL_SEND_WANTED), 0);
    CHECK(test, mail_actor_bench_find_kind(&mail_actor_test_bench, MAIL_SEND_WANTED_LONG, &wanted, sizeof wanted));
    CHECK_EQ_U64(test, wanted.channel, 2);
    CHECK_EQ_U64(test, wanted.recipient_blob_bytes, 10);
    CHECK_EQ_U64(test, wanted.text_bytes, 51);
    CHECK_EQ_MEM(test, wanted.recipient_blob_hash, 32,
                 mail_actor_find_recipient(&mail_actor_test_bench.actor.book, thread_id)->blob_hash, 32);
}

static void t_mail_actor_approved_page_comment_emits_send_wanted_long(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    uint8_t reply_id[MAIL_ID_BYTES];
    mail_actor_bench_draft spec = {.thread_id = thread_id, .text_bytes = 52U,
                                   .author_kind = MAIL_AUTHOR_PERSON, .tag = 0x0bU};
    mail_send_wanted wanted;
    CHECK(test, mail_actor_bench_open(&mail_actor_test_bench));
    CHECK(test, mail_actor_bench_seed_thread(&mail_actor_test_bench, 4U, 0x0bU, thread_id));
    CHECK(test, mail_actor_bench_add_recipient(&mail_actor_test_bench, 4U, 0x0bU,
                                               "cmt_actor_01"));
    CHECK(test, mail_actor_bench_draft_and_approve(&mail_actor_test_bench, &spec, reply_id));
    CHECK_EQ_U64(test, mail_actor_bench_count_kind(&mail_actor_test_bench, MAIL_SEND_WANTED_LONG), 1);
    CHECK_EQ_U64(test, mail_actor_bench_count_kind(&mail_actor_test_bench, MAIL_SEND_WANTED), 0);
    CHECK(test, mail_actor_bench_find_kind(&mail_actor_test_bench, MAIL_SEND_WANTED_LONG,
                                           &wanted, sizeof wanted));
    CHECK_EQ_U64(test, wanted.channel, 4);
    CHECK_EQ_U64(test, wanted.recipient_blob_bytes, 12);
    CHECK_EQ_U64(test, wanted.text_bytes, 52);
    CHECK_EQ_MEM(test, wanted.recipient_blob_hash, 32,
                 mail_actor_find_recipient(&mail_actor_test_bench.actor.book, thread_id)->blob_hash, 32);
    CHECK(test, mail_actor_bench_refold(&mail_actor_test_bench));
}

static void t_mail_actor_approved_instagram_comment_emits_send_wanted_long(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    uint8_t reply_id[MAIL_ID_BYTES];
    mail_actor_bench_draft spec = {.thread_id = thread_id, .text_bytes = 53U,
                                   .author_kind = MAIL_AUTHOR_PERSON, .tag = 0x0cU};
    mail_send_wanted wanted;
    CHECK(test, mail_actor_bench_open(&mail_actor_test_bench));
    CHECK(test, mail_actor_bench_seed_thread(&mail_actor_test_bench, 6U, 0x0cU, thread_id));
    CHECK(test, mail_actor_bench_add_recipient(&mail_actor_test_bench, 6U, 0x0cU, "ig_cmt_actor_01"));
    CHECK(test, mail_actor_bench_draft_and_approve(&mail_actor_test_bench, &spec, reply_id));
    CHECK_EQ_U64(test, mail_actor_bench_count_kind(&mail_actor_test_bench, MAIL_SEND_WANTED_LONG), 1);
    CHECK_EQ_U64(test, mail_actor_bench_count_kind(&mail_actor_test_bench, MAIL_SEND_WANTED_PAGE), 0);
    CHECK(test, mail_actor_bench_find_kind(&mail_actor_test_bench, MAIL_SEND_WANTED_LONG,
                                           &wanted, sizeof wanted));
    CHECK_EQ_U64(test, wanted.channel, 6);
    CHECK_EQ_U64(test, wanted.recipient_blob_bytes, 15);
    CHECK_EQ_U64(test, wanted.text_bytes, 53);
    CHECK(test, mail_actor_bench_refold(&mail_actor_test_bench));
}

static void t_mail_actor_approved_instagram_message_emits_send_wanted_page(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    uint8_t reply_id[MAIL_ID_BYTES];
    mail_actor_bench_draft spec = {.thread_id = thread_id, .text_bytes = 54U,
                                   .author_kind = MAIL_AUTHOR_PERSON, .tag = 0x0dU};
    mail_send_wanted_page page;
    CHECK(test, mail_actor_bench_open(&mail_actor_test_bench));
    CHECK(test, mail_actor_bench_seed_thread(&mail_actor_test_bench, 5U, 0x0dU, thread_id));
    CHECK(test, mail_actor_bench_add_recipient(&mail_actor_test_bench, 5U, 0x0dU, "ig_guest_actor_01"));
    CHECK(test, mail_actor_bench_draft_and_approve(&mail_actor_test_bench, &spec, reply_id));
    CHECK_EQ_U64(test, mail_actor_bench_count_kind(&mail_actor_test_bench, MAIL_SEND_WANTED_PAGE), 1);
    CHECK_EQ_U64(test, mail_actor_bench_count_kind(&mail_actor_test_bench, MAIL_SEND_WANTED_LONG), 0);
    CHECK(test, mail_actor_bench_find_kind(&mail_actor_test_bench, MAIL_SEND_WANTED_PAGE,
                                           &page, sizeof page));
    CHECK_EQ_U64(test, page.channel, 5);
    CHECK_EQ_U64(test, page.recipient_blob_bytes, 17);
    CHECK_EQ_U64(test, page.text_bytes, 54);
    CHECK(test, mail_actor_bench_refold(&mail_actor_test_bench));
}

static void t_mail_actor_other_channel_answers_unsupported(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    uint8_t reply_id[MAIL_ID_BYTES];
    mail_reply_unsupported notice;
    CHECK(test, mail_actor_bench_open(&mail_actor_test_bench));
    CHECK(test, mail_actor_bench_seed_thread(&mail_actor_test_bench, 7U, 2U, thread_id));
    CHECK(test, mail_actor_draft_approve(thread_id, MAIL_AUTHOR_PERSON, 2U, reply_id));
    CHECK_EQ_U64(test, mail_actor_bench_count_kind(&mail_actor_test_bench, MAIL_SEND_WANTED), 0);
    CHECK_EQ_U64(test, mail_actor_bench_count_kind(&mail_actor_test_bench, MAIL_REPLY_UNSUPPORTED), 1);
    CHECK(test, mail_actor_bench_find_kind(&mail_actor_test_bench, MAIL_REPLY_UNSUPPORTED,
                                           &notice, sizeof notice));
    CHECK_EQ_U64(test, notice.channel, 7);
    CHECK_EQ_U64(test, mail_replies_find(&mail_actor_test_bench.replies.book, reply_id)->state, 2);
    CHECK(test, mail_actor_flight_for_thread(&mail_actor_test_bench.actor.book, thread_id) == NULL);
    CHECK_EQ_STR(test, mail_actor_unsupported_text(), "Outbound replies are not supported on this channel.");
}

static void t_mail_actor_missing_recipient_blob_refuses_without_send(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    uint8_t reply_id[MAIL_ID_BYTES];
    mail_send_refused refused;
    CHECK(test, mail_actor_bench_open(&mail_actor_test_bench));
    CHECK(test, mail_actor_bench_seed_thread(&mail_actor_test_bench, 1U, 3U, thread_id));
    CHECK(test, mail_actor_draft_approve(thread_id, MAIL_AUTHOR_PERSON, 3U, reply_id));
    CHECK_EQ_U64(test, mail_actor_bench_count_kind(&mail_actor_test_bench, MAIL_SEND_WANTED), 0);
    CHECK_EQ_U64(test, mail_actor_bench_count_kind(&mail_actor_test_bench, MAIL_SEND_REFUSED), 1);
    CHECK(test, mail_actor_bench_find_kind(&mail_actor_test_bench, MAIL_SEND_REFUSED, &refused, sizeof refused));
    CHECK_EQ_U64(test, refused.reason, 7);
    CHECK_EQ_U64(test, mail_replies_find(&mail_actor_test_bench.replies.book, reply_id)->state, 5);
}

static void t_mail_actor_erased_and_dismissed_threads_refuse(ctest_t *test) {
    uint8_t thread_one[MAIL_ID_BYTES];
    uint8_t thread_two[MAIL_ID_BYTES];
    uint8_t reply_id[MAIL_ID_BYTES];
    mail_thread_erased erased = {.erased_utc = 1769940000, .person = 7U};
    mail_mark_state drop = {.person = 7U};
    mail_send_refused refused;
    CHECK(test, mail_actor_bench_open(&mail_actor_test_bench));
    CHECK(test, mail_actor_seed_tg_recipient(4U, "55000000001", thread_one));
    memcpy(erased.thread_id, thread_one, MAIL_ID_BYTES);
    CHECK(test, mail_actor_bench_step(&mail_actor_test_bench, MAIL_THREAD_ERASED, &erased, sizeof erased));
    CHECK(test, mail_actor_draft_approve(thread_one, MAIL_AUTHOR_PERSON, 4U, reply_id));
    CHECK(test, mail_actor_bench_find_kind(&mail_actor_test_bench, MAIL_SEND_REFUSED, &refused, sizeof refused));
    CHECK_EQ_U64(test, refused.reason, 4);
    CHECK(test, mail_actor_seed_tg_recipient(5U, "55000000002", thread_two));
    memcpy(drop.message_id, mail_actor_test_bench.messages.book.messages[1].message_id, MAIL_ID_BYTES);
    CHECK(test, mail_actor_bench_step(&mail_actor_test_bench, MAIL_MARK_DROPPED, &drop, sizeof drop));
    CHECK(test, mail_actor_draft_approve(thread_two, MAIL_AUTHOR_PERSON, 5U, reply_id));
    CHECK_EQ_U64(test, mail_actor_bench_count_kind(&mail_actor_test_bench, MAIL_SEND_WANTED), 0);
    CHECK(test, mail_actor_bench_find_kind(&mail_actor_test_bench, MAIL_SEND_REFUSED, &refused, sizeof refused));
    CHECK_EQ_U64(test, refused.reason, 5);
}

static void t_mail_actor_text_length_and_disclosure_checked(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    uint8_t reply_id[MAIL_ID_BYTES];
    mail_actor_bench_draft big = {.thread_id = thread_id, .text_bytes = 8193U,
                                  .author_kind = MAIL_AUTHOR_PERSON, .tag = 6U};
    mail_send_refused refused;
    mail_reply_ready forged = {.revision = 1U, .text_bytes = 30U, .approved_by = 7U, .channel = 1U};
    CHECK(test, mail_actor_bench_open(&mail_actor_test_bench));
    CHECK(test, mail_actor_seed_tg_recipient(6U, "55000000003", thread_id));
    CHECK(test, mail_actor_bench_draft_and_approve(&mail_actor_test_bench, &big, reply_id));
    CHECK(test, mail_actor_bench_find_kind(&mail_actor_test_bench, MAIL_SEND_REFUSED, &refused, sizeof refused));
    CHECK_EQ_U64(test, refused.reason, 8);
    CHECK(test, mail_actor_draft_approve(thread_id, MAIL_AUTHOR_MODEL, 7U, reply_id));
    memcpy(forged.reply_id, reply_id, MAIL_ID_BYTES);
    memcpy(forged.thread_id, thread_id, MAIL_ID_BYTES);
    memcpy(forged.recipient_mark_hash,
           mail_replies_find(&mail_actor_test_bench.replies.book, reply_id)->recipient_mark_hash,
           MAIL_HASH_BYTES);
    memcpy(forged.text_hash,
           mail_replies_find(&mail_actor_test_bench.replies.book, reply_id)->text_hash, MAIL_HASH_BYTES);
    CHECK(test, mail_actor_bench_step(&mail_actor_test_bench, MAIL_REPLY_READY, &forged, sizeof forged));
    CHECK_EQ_U64(test, mail_actor_bench_count_kind(&mail_actor_test_bench, MAIL_SEND_WANTED), 0);
}

static void t_mail_actor_outcomes_restart_and_cancel(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    uint8_t reply_id[MAIL_ID_BYTES];
    mail_send_ended ended;
    mail_reply_unknown unk;
    CHECK(test, mail_actor_bench_open(&mail_actor_test_bench));
    CHECK(test, mail_actor_seed_tg_recipient(8U, "55000000004", thread_id));
    CHECK(test, mail_actor_draft_approve(thread_id, MAIL_AUTHOR_PERSON, 8U, reply_id));
    CHECK(test, mail_actor_bench_started(&mail_actor_test_bench, 2U));
    CHECK_EQ_U64(test, mail_actor_bench_count_kind(&mail_actor_test_bench, MAIL_REPLY_UNKNOWN), 1);
    CHECK(test, mail_actor_bench_find_kind(&mail_actor_test_bench, MAIL_REPLY_UNKNOWN, &unk, sizeof unk));
    CHECK_EQ_U64(test, unk.reason, 1);
    CHECK_EQ_U64(test, mail_replies_find(&mail_actor_test_bench.replies.book, reply_id)->state, 6);
    memset(&ended, 0, sizeof ended);
    memcpy(ended.reply_id, reply_id, MAIL_ID_BYTES);
    memset(ended.far_id_hash, 0xCC, MAIL_HASH_BYTES);
    ended.outcome = MAIL_SEND_OUTCOME_SENT;
    CHECK(test, mail_actor_bench_step(&mail_actor_test_bench, MAIL_SEND_ENDED, &ended, sizeof ended));
    CHECK_EQ_U64(test, mail_actor_bench_count_kind(&mail_actor_test_bench, MAIL_REPLY_SENT), 0);
    CHECK_EQ_U64(test, mail_replies_find(&mail_actor_test_bench.replies.book, reply_id)->state, 6);
}

static void t_mail_actor_withdraw_emits_cancel_and_limits_pinned(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    uint8_t reply_id[MAIL_ID_BYTES];
    mail_reply_withdraw withdraw = {.person = 7U};
    mail_send_cancel cancel;
    CHECK(test, mail_actor_bench_open(&mail_actor_test_bench));
    CHECK_EQ_U64(test, MAIL_ACTOR_RECIPIENTS_CAP, 256);
    CHECK_EQ_U64(test, MAIL_ACTOR_IN_FLIGHT_CAP, 16);
    CHECK_EQ_U64(test, MAIL_ACTOR_TELEGRAM_TEXT_MAX, 8192);
    CHECK_EQ_U64(test, MAIL_ACTOR_TELEGRAM_CHAT_MAX, 20);
    CHECK_EQ_U64(test, MAIL_ACTOR_CHANNEL_REVIEWS, 2);
    CHECK_EQ_U64(test, MAIL_ACTOR_CHANNEL_PAGE_COMMENT, 4);
    CHECK_EQ_U64(test, MAIL_ACTOR_REVIEW_NAME_MAX, 128);
    CHECK(test, mail_actor_seed_tg_recipient(9U, "55000000005", thread_id));
    CHECK(test, mail_actor_draft_approve(thread_id, MAIL_AUTHOR_PERSON, 9U, reply_id));
    memcpy(withdraw.reply_id, reply_id, MAIL_ID_BYTES);
    CHECK(test, mail_actor_bench_step(&mail_actor_test_bench, MAIL_REPLY_WITHDRAW, &withdraw, sizeof withdraw));
    CHECK_EQ_U64(test, mail_actor_bench_count_kind(&mail_actor_test_bench, MAIL_SEND_CANCEL), 1);
    CHECK(test, mail_actor_bench_find_kind(&mail_actor_test_bench, MAIL_SEND_CANCEL, &cancel, sizeof cancel));
    CHECK_EQ_U64(test, cancel.reason, 1);
    CHECK(test, mail_actor_flight_for_thread(&mail_actor_test_bench.actor.book, thread_id) == NULL);
}

static void t_mail_actor_too_long_outcome_fails_with_too_long_class(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    uint8_t reply_id[MAIL_ID_BYTES];
    mail_send_ended ended;
    CHECK(test, mail_actor_bench_open(&mail_actor_test_bench));
    CHECK(test, mail_actor_seed_tg_recipient(10U, "55000000006", thread_id));
    CHECK(test, mail_actor_draft_approve(thread_id, MAIL_AUTHOR_PERSON, 10U, reply_id));
    memset(&ended, 0, sizeof ended);
    memcpy(ended.reply_id, reply_id, MAIL_ID_BYTES);
    ended.outcome = MAIL_SEND_OUTCOME_FAILED;
    ended.reason = MAIL_REPLY_FAIL_TOO_LONG;
    CHECK(test, mail_actor_bench_step(&mail_actor_test_bench, MAIL_SEND_ENDED, &ended, sizeof ended));
    CHECK_EQ_U64(test, mail_actor_bench_count_kind(&mail_actor_test_bench, MAIL_REPLY_FAILED_TOO_LONG), 1);
    CHECK_EQ_U64(test, mail_actor_bench_count_kind(&mail_actor_test_bench, MAIL_REPLY_FAILED), 0);
    CHECK_EQ_U64(test, mail_replies_find(&mail_actor_test_bench.replies.book, reply_id)->state, 5);
    CHECK_EQ_U64(test, mail_replies_find(&mail_actor_test_bench.replies.book, reply_id)->fail_reason, 5);
}

CTEST_SUITE("mail_actor",
            {"approved_telegram_emits_send_wanted", t_mail_actor_approved_telegram_emits_send_wanted},
            {"approved_reviews_emits_send_wanted", t_mail_actor_approved_reviews_emits_send_wanted},
            {"approved_page_comment_emits_send_wanted_long",
             t_mail_actor_approved_page_comment_emits_send_wanted_long},
            {"approved_instagram_comment_emits_send_wanted_long",
             t_mail_actor_approved_instagram_comment_emits_send_wanted_long},
            {"approved_instagram_message_emits_send_wanted_page",
             t_mail_actor_approved_instagram_message_emits_send_wanted_page},
            {"other_channel_answers_unsupported", t_mail_actor_other_channel_answers_unsupported},
            {"missing_recipient_blob_refuses_without_send",
             t_mail_actor_missing_recipient_blob_refuses_without_send},
            {"erased_and_dismissed_threads_refuse", t_mail_actor_erased_and_dismissed_threads_refuse},
            {"text_length_and_disclosure_checked", t_mail_actor_text_length_and_disclosure_checked},
            {"outcomes_restart_and_cancel", t_mail_actor_outcomes_restart_and_cancel},
            {"withdraw_emits_cancel_and_limits_pinned", t_mail_actor_withdraw_emits_cancel_and_limits_pinned},
            {"too_long_outcome_fails_with_too_long_class",
             t_mail_actor_too_long_outcome_fails_with_too_long_class})
