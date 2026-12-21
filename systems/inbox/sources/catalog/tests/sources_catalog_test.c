#include <stddef.h>

#include "ctest/ctest.h"
#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/declare/catalog/declare_catalog.h"
#include "lib/mod/hooks/catalog/hooks_catalog.h"
#include "lib/mod/io/catalog/io_catalog.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/inbox/sources/catalog/sources_catalog.h"

static void t_catalog_identity_and_counts_pinned(ctest_t *test) {
    CHECK_EQ_STR(test, sources_catalog.name, "inbox.sources");
    CHECK_EQ_U64(test, sources_catalog.scope, 2);
    CHECK_EQ_U64(test, SOURCES_SYSTEM_NUMBER, 8);
    CHECK_EQ_U64(test, sources_catalog.entry_count, 50);
    CHECK_EQ_U64(test, sources_catalog.library_count, 6);
    CHECK(test, sources_catalog.libraries[0] == &clock_library);
    CHECK(test, sources_catalog.libraries[1] == &io_library);
    CHECK(test, sources_catalog.libraries[2] == &outcall_library);
    CHECK(test, sources_catalog.libraries[3] == &call_library);
    CHECK(test, sources_catalog.libraries[4] == &declare_library);
    CHECK(test, sources_catalog.libraries[5] == &hooks_library);
}

static void t_entry_kinds_and_names_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, SOURCES_POLL_STARTED, 8192);
    CHECK_EQ_U64(test, SOURCES_POLL_ENDED, 8193);
    CHECK_EQ_U64(test, SOURCES_OFFSET_ADVANCED, 8194);
    CHECK_EQ_U64(test, SOURCES_CHAT_ADDED, 8195);
    CHECK_EQ_U64(test, SOURCES_CHAT_REMOVED, 8196);
    CHECK_EQ_U64(test, SOURCES_SETTINGS_SET, 8197);
    CHECK_EQ_U64(test, SOURCES_STOPPED, 8198);
    CHECK_EQ_U64(test, SOURCES_REJECTED, 8199);
    CHECK_EQ_U64(test, SOURCES_TEXT_SPAN, 8200);
    CHECK_EQ_U64(test, SOURCES_MESSAGE_READY, 8201);
    CHECK_EQ_U64(test, SOURCES_CLOCK_TICK, 8202);
    CHECK_EQ_U64(test, SOURCES_CLOCK_WAKE, 8203);
    CHECK_EQ_U64(test, SOURCES_OUTCALL_WANT, 8204);
    CHECK_EQ_U64(test, SOURCES_OUTCALL_GO, 8205);
    CHECK_EQ_U64(test, SOURCES_OUTCALL_RESULT, 8206);
    CHECK_EQ_U64(test, SOURCES_OUTCALL_DONE, 8207);
    CHECK_EQ_U64(test, SOURCES_OUTCALL_REQUEST, 8208);
    CHECK_EQ_U64(test, SOURCES_OUTCALL_ANSWERED, 8209);
    CHECK_EQ_STR(test, sources_catalog.entries[17]->name, "outcall.answered");
}

static void t_review_kinds_and_names_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, SOURCES_REVIEW_SEEN, 8210);
    CHECK_EQ_U64(test, SOURCES_REVIEWS_SUMMARY, 8211);
    CHECK_EQ_U64(test, SOURCES_REVIEWS_STOPPED, 8212);
    CHECK_EQ_U64(test, SOURCES_REVIEWS_SETTINGS, 8213);
    CHECK_EQ_U64(test, SOURCES_REVIEWS_PAGE, 8214);
    CHECK_EQ_U64(test, SOURCES_REVIEWS_MARK, 8215);
    CHECK_EQ_STR(test, sources_catalog.entries[18]->name, "sources.review_seen");
    CHECK_EQ_STR(test, sources_catalog.entries[23]->name, "sources.reviews_mark");
    CHECK_EQ_U64(test, SOURCES_IO_BLOB_STORED, 8216);
    CHECK_EQ_STR(test, sources_catalog.entries[24]->name, "io.blob_stored");
}

static void t_struct_sizes_and_offsets_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(sources_poll_started), 16);
    CHECK_EQ_U64(test, offsetof(sources_poll_started, call), 8);
    CHECK_EQ_U64(test, offsetof(sources_poll_started, limit), 12);
    CHECK_EQ_U64(test, offsetof(sources_poll_started, timeout_s), 13);
    CHECK_EQ_U64(test, sizeof(sources_poll_ended), 32);
    CHECK_EQ_U64(test, offsetof(sources_poll_ended, updates), 16);
    CHECK_EQ_U64(test, offsetof(sources_poll_ended, outcome), 26);
    CHECK_EQ_U64(test, sizeof(sources_offset_advanced), 16);
    CHECK_EQ_U64(test, sizeof(sources_chat_change), 40);
    CHECK_EQ_U64(test, offsetof(sources_chat_change, channel), 32);
    CHECK_EQ_U64(test, sizeof(sources_settings_set), 8);
    CHECK_EQ_U64(test, offsetof(sources_settings_set, limit), 6);
    CHECK_EQ_U64(test, sizeof(sources_stopped), 8);
    CHECK_EQ_U64(test, offsetof(sources_stopped, reason), 6);
    CHECK_EQ_U64(test, sizeof(sources_rejected), 40);
    CHECK_EQ_U64(test, sizeof(sources_text_span), 120);
    CHECK_EQ_U64(test, offsetof(sources_text_span, received_utc), 96);
    CHECK_EQ_U64(test, offsetof(sources_text_span, offset), 104);
    CHECK_EQ_U64(test, offsetof(sources_text_span, raw_bytes), 108);
    CHECK_EQ_U64(test, offsetof(sources_text_span, text_bytes), 112);
    CHECK_EQ_U64(test, offsetof(sources_text_span, in_blob), 116);
    CHECK_EQ_U64(test, sizeof(sources_message_ready), 136);
    CHECK_EQ_U64(test, offsetof(sources_message_ready, text_bytes), 128);
    CHECK_EQ_U64(test, offsetof(sources_message_ready, channel), 132);
}

static void t_review_struct_sizes_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(sources_review_seen), 88);
    CHECK_EQ_U64(test, offsetof(sources_review_seen, stars), 80);
    CHECK_EQ_U64(test, sizeof(sources_reviews_summary), 16);
    CHECK_EQ_U64(test, sizeof(sources_reviews_stopped), 8);
    CHECK_EQ_U64(test, sizeof(sources_reviews_settings), 8);
    CHECK_EQ_U64(test, sizeof(sources_reviews_page), 32);
    CHECK_EQ_U64(test, sizeof(sources_reviews_mark), 24);
}

static void t_enums_and_limits_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, SOURCES_HASH_BYTES, 32);
    CHECK_EQ_U64(test, SOURCES_CHANNEL_TELEGRAM, 1);
    CHECK_EQ_U64(test, SOURCES_CHANNELS_MAX, 16);
    CHECK_EQ_U64(test, SOURCES_ALLOW_CAP, 64);
    CHECK_EQ_U64(test, SOURCES_SERVICE_TELEGRAM, 1);
    CHECK_EQ_U64(test, SOURCES_OP_GET_UPDATES, 1);
    CHECK_EQ_U64(test, SOURCES_LIMIT_DEFAULT, 20);
    CHECK_EQ_U64(test, SOURCES_LIMIT_MIN, 1);
    CHECK_EQ_U64(test, SOURCES_LIMIT_MAX, 64);
    CHECK_EQ_U64(test, SOURCES_PERIOD_DEFAULT_S, 60);
    CHECK_EQ_U64(test, SOURCES_PERIOD_MIN_S, 10);
    CHECK_EQ_U64(test, SOURCES_PERIOD_MAX_S, 86400);
    CHECK_EQ_U64(test, SOURCES_TIMEOUT_DEFAULT_S, 0);
    CHECK_EQ_U64(test, SOURCES_TIMEOUT_MAX_S, 60);
    CHECK_EQ_U64(test, SOURCES_STOP_NONE, 0);
    CHECK_EQ_U64(test, SOURCES_STOP_CONFLICT, 1);
    CHECK_EQ_U64(test, SOURCES_STOP_UNAUTHORIZED, 2);
    CHECK_EQ_U64(test, SOURCES_REJECT_FULL, 1);
    CHECK_EQ_U64(test, SOURCES_REJECT_BAD_CHANNEL, 2);
    CHECK_EQ_U64(test, SOURCES_REJECT_BAD_HASH, 3);
    CHECK_EQ_U64(test, SOURCES_REJECT_BAD_SETTING, 4);
    CHECK_EQ_U64(test, SOURCES_REJECT_BAD_INPUT, 5);
    CHECK_EQ_U64(test, SOURCES_REJECT_STOPPED, 6);
}

static void t_review_enums_and_limits_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, SOURCES_CHANNEL_REVIEWS, 2);
    CHECK_EQ_U64(test, SOURCES_SERVICE_REVIEWS, 2);
    CHECK_EQ_U64(test, SOURCES_OP_LIST_REVIEWS, 2);
    CHECK_EQ_U64(test, SOURCES_OP_REFRESH_TOKEN, 3);
    CHECK_EQ_U64(test, SOURCES_REVIEWS_PAGE_SIZE, 50);
    CHECK_EQ_U64(test, SOURCES_REVIEWS_PAGES_MAX, 3);
    CHECK_EQ_U64(test, SOURCES_REVIEWS_PERIOD_DEFAULT_S, 3600);
    CHECK_EQ_U64(test, SOURCES_REVIEWS_PERIOD_MIN_S, 60);
    CHECK_EQ_U64(test, SOURCES_REVIEWS_PERIOD_MAX_S, 86400);
    CHECK_EQ_U64(test, SOURCES_REVIEWS_COLD_DEFAULT_DAYS, 7);
    CHECK_EQ_U64(test, SOURCES_REVIEWS_COLD_MIN_DAYS, 0);
    CHECK_EQ_U64(test, SOURCES_REVIEWS_COLD_MAX_DAYS, 90);
    CHECK_EQ_U64(test, SOURCES_REVIEWS_STOP_PERMISSION, 3);
    CHECK_EQ_U64(test, SOURCES_REVIEWS_STOP_NOT_FOUND, 4);
}

static void t_own_entries_carry_no_tail(ctest_t *test) {
    for (uint16_t index = 0; index < 10; index++) {
        CHECK_EQ_I64(test, sources_catalog.entries[index]->tail, EV_TAIL_NONE);
        CHECK_EQ_U64(test, sources_catalog.entries[index]->tail_max_bytes, 0);
    }
    for (uint16_t index = 18; index < 24; index++) {
        if (index == 22) {
            CHECK_EQ_I64(test, sources_catalog.entries[index]->tail, EV_TAIL_TEXT);
            CHECK_EQ_U64(test, sources_catalog.entries[index]->tail_max_bytes, 1024);
            continue;
        }
        CHECK_EQ_I64(test, sources_catalog.entries[index]->tail, EV_TAIL_NONE);
        CHECK_EQ_U64(test, sources_catalog.entries[index]->tail_max_bytes, 0);
    }
}

static void t_hook_kinds_and_names_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, SOURCES_HOOK_RECEIVED, 8217);
    CHECK_EQ_U64(test, SOURCES_HOOK_SETTINGS, 8218);
    CHECK_EQ_U64(test, SOURCES_HOOK_SEEN, 8219);
    CHECK_EQ_U64(test, SOURCES_HOOK_ENDED, 8220);
    CHECK_EQ_STR(test, sources_catalog.entries[25]->name, "sources.hook_received");
    CHECK_EQ_STR(test, sources_catalog.entries[26]->name, "sources.hook_settings");
    CHECK_EQ_STR(test, sources_catalog.entries[27]->name, "sources.hook_seen");
    CHECK_EQ_STR(test, sources_catalog.entries[28]->name, "sources.hook_ended");
    CHECK_EQ_U64(test, SOURCES_CHANNEL_PAGE_MESSAGE, 3);
    CHECK_EQ_U64(test, SOURCES_CHANNEL_PAGE_COMMENT, 4);
    CHECK_EQ_U64(test, SOURCES_CHANNEL_INSTAGRAM_MESSAGE, 5);
    CHECK_EQ_U64(test, SOURCES_CHANNEL_INSTAGRAM_COMMENT, 6);
    CHECK_EQ_U64(test, SOURCES_HOOK_PRODUCT_PAGE, 1);
    CHECK_EQ_U64(test, SOURCES_HOOK_PRODUCT_INSTAGRAM, 2);
}

static void t_inbox_sources_lists_hooks_received_entry(ctest_t *test) {
    CHECK_EQ_U64(test, SOURCES_HOOKS_RECEIVED, 8241);
    CHECK_EQ_U64(test, sources_catalog.entry_count, 50);
    CHECK_EQ_U64(test, sources_catalog.library_count, 6);
    CHECK(test, sources_catalog.entries[49] == &hooks_received_entry);
    CHECK_EQ_STR(test, sources_catalog.entries[49]->name, "hooks.received");
    CHECK(test, sources_catalog.libraries[5] == &hooks_library);
    CHECK_EQ_U64(test, sizeof(hooks_received), 48);
    CHECK_EQ_STR(test, sources_catalog.entries[25]->name, "sources.hook_received");
}

static void t_hook_struct_sizes_and_limits_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(sources_hook_received), 48);
    CHECK_EQ_U64(test, offsetof(sources_hook_received, arrived_utc), 32);
    CHECK_EQ_U64(test, offsetof(sources_hook_received, byte_count), 40);
    CHECK_EQ_U64(test, offsetof(sources_hook_received, product), 44);
    CHECK_EQ_U64(test, sizeof(sources_hook_account), 40);
    CHECK_EQ_U64(test, sizeof(sources_hook_settings), 16);
    CHECK_EQ_U64(test, sizeof(sources_hook_seen), 88);
    CHECK_EQ_U64(test, offsetof(sources_hook_seen, window_closes_utc), 72);
    CHECK_EQ_U64(test, sizeof(sources_hook_ended), 56);
    CHECK_EQ_U64(test, SOURCES_HOOK_ACCOUNTS_MAX, 8);
    CHECK_EQ_U64(test, SOURCES_HOOK_DEDUP_CAP, 256);
    CHECK_EQ_U64(test, SOURCES_HOOK_ITEMS_MAX, 32);
    CHECK_EQ_U64(test, SOURCES_HOOK_DM_WINDOW_DEFAULT_S, 86400);
    CHECK_EQ_U64(test, SOURCES_HOOK_COMMENT_WINDOW_DEFAULT_S, 604800);
    CHECK_EQ_I64(test, sources_catalog.entries[26]->tail, EV_TAIL_RECORDS);
    CHECK_EQ_U64(test, sources_catalog.entries[26]->tail_max_bytes, 320);
    CHECK_EQ_U64(test, sources_catalog.entries[26]->tail_record_bytes, 40);
}

static void t_submit_kinds_and_table_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, SOURCES_CALL_ASKED, 8221);
    CHECK_EQ_U64(test, SOURCES_CALL_REPLY, 8222);
    CHECK_EQ_U64(test, SOURCES_DECLARE_ROW, 8223);
    CHECK_EQ_U64(test, SOURCES_SUBMIT_SETTINGS, 8224);
    CHECK_EQ_U64(test, SOURCES_SUBMIT_SEEN, 8225);
    CHECK_EQ_U64(test, SOURCES_SUBMIT_REFUSED, 8226);
    CHECK_EQ_U64(test, SOURCES_SUBMIT_ANSWERED, 8227);
    CHECK_EQ_STR(test, sources_catalog.entries[29]->name, "call.asked");
    CHECK_EQ_STR(test, sources_catalog.entries[30]->name, "call.reply");
    CHECK_EQ_STR(test, sources_catalog.entries[31]->name, "declare.row");
    CHECK_EQ_STR(test, sources_catalog.entries[32]->name, "sources.submit_settings");
    CHECK_EQ_STR(test, sources_catalog.entries[33]->name, "sources.submit_seen");
    CHECK_EQ_STR(test, sources_catalog.entries[34]->name, "sources.submit_refused");
    CHECK_EQ_STR(test, sources_catalog.entries[35]->name, "sources.submit_answered");
    CHECK_EQ_U64(test, SOURCES_CHANNEL_MAIL, 7);
    CHECK_EQ_I64(test, declare_table_check(&sources_submit_table), DECLARE_FINE);
    CHECK_EQ_U64(test, sources_submit_table.tool_count, 6);
    CHECK_EQ_STR(test, sources_submit_rows[0].name, "inbox_submit");
    CHECK_EQ_STR(test, sources_submit_rows[1].name, "inbox_known");
    CHECK_EQ_STR(test, sources_submit_rows[2].name, "inbox_source_settings");
    CHECK_EQ_STR(test, sources_submit_rows[3].name, "inbox_source_set");
    CHECK_EQ_STR(test, sources_submit_rows[4].name, "inbox_caller_add");
    CHECK_EQ_STR(test, sources_submit_rows[5].name, "inbox_caller_remove");
}

static void t_submit_sizes_and_limits_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(sources_submit_site), 40);
    CHECK_EQ_U64(test, sizeof(sources_submit_settings), 144);
    CHECK_EQ_U64(test, sizeof(sources_submit_seen), 80);
    CHECK_EQ_U64(test, sizeof(sources_submit_refused), 40);
    CHECK_EQ_U64(test, sizeof(sources_submit_answered), 40);
    CHECK_EQ_U64(test, SOURCES_SUBMIT_SITES_MAX, 16);
    CHECK_EQ_U64(test, SOURCES_SUBMIT_WORKERS_MAX, 4);
    CHECK_EQ_U64(test, SOURCES_SUBMIT_DEDUP_CAP, 1024);
    CHECK_EQ_U64(test, SOURCES_SUBMIT_KNOWN_MAX, 32);
    CHECK_EQ_U64(test, SOURCES_SUBMIT_RATE_DEFAULT, 120);
    CHECK_EQ_U64(test, SOURCES_SUBMIT_RATE_MAX, 256);
    CHECK_EQ_U64(test, SOURCES_SUBMIT_RATE_WINDOW_S, 3600);
    CHECK_EQ_U64(test, SOURCES_SUBMIT_TEXT_BYTES_MAX, 1048576);
    CHECK_EQ_I64(test, sources_catalog.entries[32]->tail, EV_TAIL_RECORDS);
    CHECK_EQ_U64(test, sources_catalog.entries[32]->tail_max_bytes, 640);
    CHECK_EQ_I64(test, sources_catalog.entries[35]->tail, EV_TAIL_TEXT);
    CHECK_EQ_U64(test, sources_catalog.entries[35]->tail_max_bytes, 256);
    CHECK_EQ_U64(test, SOURCES_MESSAGE_WINDOW, 8228);
    CHECK_EQ_STR(test, sources_catalog.entries[36]->name, "sources.message_window");
    CHECK_EQ_U64(test, sizeof(sources_message_window), 48);
    CHECK_EQ_U64(test, offsetof(sources_message_window, window_closes_utc), 32);
    CHECK_EQ_U64(test, offsetof(sources_message_window, channel), 40);
    CHECK_EQ_I64(test, sources_catalog.entries[36]->tail, EV_TAIL_NONE);
}

static void t_setup_entries_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, SOURCES_SOURCE_ENABLED_SET, 8229);
    CHECK_EQ_STR(test, sources_catalog.entries[37]->name, "sources.source_enabled_set");
    CHECK_EQ_U64(test, sizeof(sources_source_enabled_set), 8);
    CHECK_EQ_U64(test, SOURCES_SETUP_VIEWED, 8230);
    CHECK_EQ_STR(test, sources_catalog.entries[38]->name, "sources.setup_viewed");
    CHECK_EQ_U64(test, sizeof(sources_setup_viewed), 40);
}

static void t_send_entries_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, SOURCES_OUTCALL_REQUEST_BLOBS, 8231);
    CHECK_EQ_U64(test, SOURCES_OUTCALL_ANSWERED_BLOBS, 8232);
    CHECK_EQ_U64(test, SOURCES_RECIPIENT_BLOB, 8233);
    CHECK_EQ_U64(test, SOURCES_SEND_WANTED, 8234);
    CHECK_EQ_U64(test, SOURCES_SEND_ENDED, 8235);
    CHECK_EQ_U64(test, SOURCES_SEND_CANCEL, 8236);
    CHECK_EQ_STR(test, sources_catalog.entries[39]->name, "outcall.request_blobs");
    CHECK_EQ_STR(test, sources_catalog.entries[40]->name, "outcall.answered_blobs");
    CHECK_EQ_STR(test, sources_catalog.entries[41]->name, "sources.recipient_blob");
    CHECK_EQ_STR(test, sources_catalog.entries[42]->name, "sources.send_wanted");
    CHECK_EQ_STR(test, sources_catalog.entries[43]->name, "sources.send_ended");
    CHECK_EQ_STR(test, sources_catalog.entries[44]->name, "sources.send_cancel");
    CHECK_EQ_U64(test, sizeof(sources_recipient_blob), 104);
    CHECK_EQ_U64(test, sizeof(sources_send_wanted), 160);
    CHECK_EQ_U64(test, sizeof(sources_send_ended), 64);
    CHECK_EQ_U64(test, sizeof(sources_send_cancel), 24);
    CHECK_EQ_U64(test, SOURCES_SERVICE_TELEGRAM_SEND, 3);
    CHECK_EQ_U64(test, SOURCES_OP_SEND_MESSAGE, 4);
    CHECK_EQ_U64(test, SOURCES_SERVICE_REVIEWS_SEND, 4);
    CHECK_EQ_U64(test, SOURCES_OP_REPLY_REVIEW, 5);
    CHECK_EQ_U64(test, SOURCES_REVIEWS_SEND_MAX_ATTEMPTS, 3);
    CHECK_EQ_U64(test, SOURCES_REVIEWS_SEND_TEXT_MAX_BYTES, 4096);
    CHECK_EQ_U64(test, SOURCES_SERVICE_PAGE_SEND, 5);
    CHECK_EQ_U64(test, SOURCES_OP_REPLY_COMMENT, 6);
    CHECK_EQ_U64(test, SOURCES_PAGE_SEND_TEXT_MAX_BYTES, 8192);
}

static void t_long_send_entries_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, SOURCES_SEND_FAIL_TOO_LONG, 5);
    CHECK_EQ_U64(test, SOURCES_RECIPIENT_BLOB_LONG_MAX_BYTES, 128);
    CHECK_EQ_U64(test, SOURCES_REVIEWS_TARGET_MAX_BYTES, 32);
    CHECK_EQ_U64(test, SOURCES_REVIEWS_TARGET, 8237);
    CHECK_EQ_U64(test, SOURCES_RECIPIENT_BLOB_LONG, 8238);
    CHECK_EQ_U64(test, SOURCES_SEND_WANTED_LONG, 8239);
    CHECK_EQ_U64(test, SOURCES_SEND_WANTED_PAGE, 8240);
    CHECK_EQ_U64(test, SOURCES_OP_REPLY_COMMENT, 6);
    CHECK_EQ_U64(test, SOURCES_OP_REPLY_MESSAGE, 7);
    CHECK_EQ_U64(test, SOURCES_SERVICE_INSTAGRAM_SEND, 6);
    CHECK_EQ_U64(test, SOURCES_OP_REPLY_INSTAGRAM_COMMENT, 8);
    CHECK_EQ_U64(test, SOURCES_OP_REPLY_INSTAGRAM_MESSAGE, 9);
    CHECK_EQ_U64(test, SOURCES_INSTAGRAM_SEND_TEXT_MAX_BYTES, 8192);
    CHECK_EQ_STR(test, sources_catalog.entries[45]->name, "sources.reviews_target");
    CHECK_EQ_STR(test, sources_catalog.entries[46]->name, "sources.recipient_blob_long");
    CHECK_EQ_STR(test, sources_catalog.entries[47]->name, "sources.send_wanted_long");
    CHECK_EQ_STR(test, sources_catalog.entries[48]->name, "sources.send_wanted_page");
    CHECK_EQ_U64(test, sizeof(sources_reviews_target), 72);
    CHECK_EQ_U64(test, sizeof(sources_send_wanted_page), 168);
    CHECK_EQ_I64(test, sources_catalog.entries[45]->tail, EV_TAIL_NONE);
    CHECK_EQ_I64(test, sources_catalog.entries[46]->tail, EV_TAIL_NONE);
    CHECK_EQ_I64(test, sources_catalog.entries[47]->tail, EV_TAIL_NONE);
    CHECK_EQ_I64(test, sources_catalog.entries[48]->tail, EV_TAIL_NONE);
}

CTEST_SUITE("sources_catalog",
            {"catalog_identity_and_counts_pinned", t_catalog_identity_and_counts_pinned},
            {"entry_kinds_and_names_pinned", t_entry_kinds_and_names_pinned},
            {"review_kinds_and_names_pinned", t_review_kinds_and_names_pinned},
            {"struct_sizes_and_offsets_pinned", t_struct_sizes_and_offsets_pinned},
            {"review_struct_sizes_pinned", t_review_struct_sizes_pinned},
            {"enums_and_limits_pinned", t_enums_and_limits_pinned},
            {"review_enums_and_limits_pinned", t_review_enums_and_limits_pinned},
            {"own_entries_carry_no_tail", t_own_entries_carry_no_tail},
            {"hook_kinds_and_names_pinned", t_hook_kinds_and_names_pinned},
            {"inbox_sources_lists_hooks_received_entry", t_inbox_sources_lists_hooks_received_entry},
            {"hook_struct_sizes_and_limits_pinned", t_hook_struct_sizes_and_limits_pinned},
            {"submit_kinds_and_table_pinned", t_submit_kinds_and_table_pinned},
            {"submit_sizes_and_limits_pinned", t_submit_sizes_and_limits_pinned},
            {"setup_entries_pinned", t_setup_entries_pinned},
            {"send_entries_pinned", t_send_entries_pinned},
            {"long_send_entries_pinned", t_long_send_entries_pinned})
