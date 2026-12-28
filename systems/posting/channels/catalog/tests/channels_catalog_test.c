#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/declare/catalog/declare_catalog.h"
#include "lib/mod/io/catalog/io_catalog.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/posting/channels/catalog/channels_catalog.h"
#include "systems/posting/channels/catalog/channels_lock.h"

typedef struct expected_kind {
    uint16_t kind;
    uint16_t number;
    const ev_entry *entry;
} expected_kind;

static const expected_kind expected[] = {
    {CHANNELS_SWITCH_SET, 8192, &channels_switch_set_entry},
    {CHANNELS_STARTED, 8193, &channels_started_entry},
    {CHANNELS_ENDED, 8194, &channels_ended_entry},
    {CHANNELS_CHECK_WANTED, 8195, &channels_check_wanted_entry},
    {CHANNELS_CHECK_RESULT, 8196, &channels_check_result_entry},
    {CHANNELS_ALERT, 8197, &channels_alert_entry},
    {CHANNELS_CLOCK_TICK, 8198, &clock_tick_entry},
    {CHANNELS_CLOCK_WAKE, 8199, &clock_wake_entry},
    {CHANNELS_OUTCALL_WANT, 8200, &outcall_want_entry},
    {CHANNELS_OUTCALL_GO, 8201, &outcall_go_entry},
    {CHANNELS_OUTCALL_RESULT, 8202, &outcall_result_entry},
    {CHANNELS_OUTCALL_DONE, 8203, &outcall_done_entry},
    {CHANNELS_OUTCALL_REQUEST, 8204, &outcall_request_entry},
    {CHANNELS_OUTCALL_ANSWERED, 8205, &outcall_answered_entry},
    {CHANNELS_WATCH_CONFIG, 8206, &channels_watch_config_entry},
    {CHANNELS_WATCH_STARTED, 8207, &channels_watch_started_entry},
    {CHANNELS_CONFIRMED, 8208, &channels_confirmed_entry},
    {CHANNELS_GONE, 8209, &channels_gone_entry},
    {CHANNELS_REJECTED_AFTER, 8210, &channels_rejected_after_entry},
    {CHANNELS_WATCH_UNTIL_SET, 8211, &channels_watch_until_set_entry},
    {CHANNELS_REFUSAL_TEXT, 8212, &channels_refusal_text_entry},
    {CHANNELS_IO_BLOB_STORED, 8213, &io_blob_stored_entry},
    {CHANNELS_CALL_ASKED, 8214, &call_asked_entry},
    {CHANNELS_CALL_REPLY, 8215, &call_reply_entry},
    {CHANNELS_DECLARE_ROW, 8216, &declare_row_entry},
    {CHANNELS_SETUP_AUDITED, 8217, &channels_setup_audited_entry},
    {CHANNELS_ADDRESS, 8218, &channels_address_entry},
    {CHANNELS_CAROUSEL_ITEM_READY, 8219, &channels_carousel_item_ready_entry},
    {CHANNELS_QUOTA_READ, 8220, &channels_quota_read_entry},
    {CHANNELS_QUOTA_FAILED, 8221, &channels_quota_failed_entry},
    {CHANNELS_OUTCALL_REQUEST_HEADERS, 8222, &outcall_request_headers_entry},
    {CHANNELS_OUTCALL_ANSWERED_HEADERS, 8223, &outcall_answered_headers_entry},
    {CHANNELS_STORY_REFUSED, 8224, &channels_story_refused_entry},
    {CHANNELS_KEY_CHANGED, 8225, &channels_key_changed_entry},
    {CHANNELS_KEY_PAGE, 8226, &channels_key_page_entry},
    {CHANNELS_NOTICE_ENDED, 8227, &channels_notice_ended_entry},
    {CHANNELS_PICTURE_WANTED, 8228, &channels_picture_wanted_entry},
    {CHANNELS_PICTURE_SAID, 8229, &channels_picture_said_entry},
    {CHANNELS_SWITCH_ASKED, 8230, &channels_switch_asked_entry},
    {CHANNELS_STORE_SEEN, 8231, &channels_store_seen_entry},
};

enum { EXPECTED_COUNT = sizeof expected / sizeof expected[0] };

static size_t count_lines(const char *line) {
    size_t found = 0;
    size_t length = strlen(line);
    for (size_t position = 0; position + length <= channels_lock_len; position++) {
        bool starts_line = position == 0 || channels_lock[position - 1] == '\n';
        if (starts_line && memcmp(channels_lock + position, line, length) == 0) found++;
    }
    return found;
}

static void t_catalog_identity_and_counts(ctest_t *test) {
    CHECK_EQ_STR(test, channels_catalog.name, "posting.channels");
    CHECK_EQ_U64(test, channels_catalog.scope, 2);
    CHECK_EQ_U64(test, channels_catalog.entry_count, 40);
    CHECK_EQ_U64(test, channels_catalog.library_count, 5);
    CHECK(test, channels_catalog.libraries[0] == &clock_library);
    CHECK(test, channels_catalog.libraries[1] == &outcall_library);
    CHECK(test, channels_catalog.libraries[2] == &io_library);
    CHECK(test, channels_catalog.libraries[3] == &call_library);
    CHECK(test, channels_catalog.libraries[4] == &declare_library);
}

static void t_kinds_numbered_from_scope_two_base(ctest_t *test) {
    for (size_t index = 0; index < EXPECTED_COUNT; index++) {
        CHECK_EQ_U64(test, expected[index].kind, expected[index].number);
        CHECK_EQ_U64(test, expected[index].kind, 8192 + index);
        CHECK(test, evcat_entry(&channels_catalog, expected[index].kind) == expected[index].entry);
    }
    CHECK(test, evcat_entry(&channels_catalog, 8232) == NULL);
    CHECK(test, evcat_entry(&channels_catalog, 0) == NULL);
    CHECK(test, evcat_entry(&channels_catalog, 12288) == NULL);
}

static void t_own_entries_are_external_and_consumed(ctest_t *test) {
    for (size_t index = 0; index < CHANNELS_OWN_COUNT; index++) {
        const ev_entry *entry = channels_catalog.entries[index];
        CHECK_EQ_I64(test, entry->border, EV_EXTERNAL);
        CHECK_EQ_I64(test, entry->use, EV_CONSUMED);
    }
    for (size_t index = 14; index < 14 + CHANNELS_WATCH_COUNT; index++) {
        const ev_entry *entry = channels_catalog.entries[index];
        CHECK_EQ_I64(test, entry->border, EV_EXTERNAL);
        CHECK_EQ_I64(test, entry->use, EV_CONSUMED);
    }
}

static void t_lock_names_catalog_entries_and_head(ctest_t *test) {
    char line[EVCAT_LOCK_LINE_BYTES];
    CHECK_EQ_U64(test, count_lines("lock 1 posting.channels 2\n"), 1);
    for (size_t index = 0; index < EXPECTED_COUNT; index++) {
        snprintf(line, sizeof line, "%zu %s ", index, expected[index].entry->name);
        CHECK_EQ_U64(test, count_lines(line), 1);
    }
    CHECK_EQ_U64(test, count_lines(
        "head 40 fde61bab5676d0598fd94b9f2f08a7923699ae5c9e1521629c261f0c8e4974cb\n"), 1);
}

static void t_every_head_up_to_the_last_entry_is_made(ctest_t *test) {
    static const uint16_t made[] = {14, 20, 22, 27, 30, 32, 33, 35, 36, 38, 39, 40};
    uint8_t head[EVCAT_HASH_BYTES];
    for (size_t index = 0; index < sizeof made / sizeof made[0]; index++) CHECK(test, evcat_head(&channels_catalog, made[index], head));
    CHECK(test, !evcat_head(&channels_catalog, 41, head));
}

CTEST_SUITE("channels_catalog",
            {"catalog_identity_and_counts", t_catalog_identity_and_counts},
            {"kinds_numbered_from_scope_two_base", t_kinds_numbered_from_scope_two_base},
            {"own_entries_are_external_and_consumed", t_own_entries_are_external_and_consumed},
            {"lock_names_catalog_entries_and_head", t_lock_names_catalog_entries_and_head},
            {"every_head_up_to_the_last_entry_is_made", t_every_head_up_to_the_last_entry_is_made})
